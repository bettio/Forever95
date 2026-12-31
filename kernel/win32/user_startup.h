/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _USER_STARTUP_H_
#define _USER_STARTUP_H_

#ifdef __cplusplus
extern "C" {
#endif

/*
 * The user-mode code that starts and ends a process (protected-runtime spec
 * §10.4). It runs in the program's ring, out of the KERNEL32 image, and reads
 * what to do from a startup block the kernel fills and the program can only
 * read. The kernel never calls a DllMain or an entry point itself.
 *
 * Shared with the assembly, so values only.
 */

/* The block: the page after the command line in the parameters reservation. */
#define USER_STARTUP_BLOCK 0x7FFD1000

#define USER_STARTUP_EXE_ENTRY 0x00
#define USER_STARTUP_EXIT_PROCESS 0x04
#define USER_STARTUP_ATTACH_COUNT 0x08
#define USER_STARTUP_DETACH_COUNT 0x0C

/* Two lists of {entry point, module base}, one per DLL that has an entry point. */
#define USER_STARTUP_ATTACH_LIST 0x10
#define USER_STARTUP_LIST_ENTRY_SIZE 8
#define USER_STARTUP_LIST_LEN 64
#define USER_STARTUP_DETACH_LIST                                                                   \
    (USER_STARTUP_ATTACH_LIST + USER_STARTUP_LIST_LEN * USER_STARTUP_LIST_ENTRY_SIZE)
#define USER_STARTUP_BLOCK_SIZE                                                                    \
    (USER_STARTUP_DETACH_LIST + USER_STARTUP_LIST_LEN * USER_STARTUP_LIST_ENTRY_SIZE)

/*
 * After the block, the process's control handlers, oldest first, and how
 * many, which SetConsoleCtrlHandler keeps and the control thread reads.
 */
#define USER_STARTUP_CTRL_COUNT USER_STARTUP_BLOCK_SIZE
#define USER_STARTUP_CTRL_LIST (USER_STARTUP_CTRL_COUNT + 4)
#define USER_STARTUP_CTRL_LEN 16

/*
 * After the control handlers, the filter SetUnhandledExceptionFilter keeps,
 * which an exception no frame took is shown to before the process ends
 * (ADR-247).
 */
#define USER_STARTUP_TOP_FILTER (USER_STARTUP_CTRL_LIST + USER_STARTUP_CTRL_LEN * 4)

/* After the filter, how many entries of USER_SECTIONS there is memory for. */
#define USER_STARTUP_SECTION_COUNT (USER_STARTUP_TOP_FILTER + 4)

/*
 * The critical sections of a process, where its own code takes and leaves them
 * (ADR-1000): an entry for each, by the low bits of the section's name, in
 * pages of the parameters reservation that the kernel gives as sections come
 * to need them. The program can write what it likes there and harms nobody
 * else by it: the kernel fills an entry in and clears it, and reads none.
 */
#define USER_SECTIONS 0x7FFD8000
#define USER_SECTIONS_MOST 2048
#define USER_SECTION_SIZE_SHIFT 4
#define USER_SECTION_INDEX_MASK 0x7FFF
#define USER_SECTION_NAME 0x00
/* How many threads have it or want it, less one. */
#define USER_SECTION_WANTED 0x04
#define USER_SECTION_OWNER 0x08
/* How often its owner has entered it since the first time. */
#define USER_SECTION_AGAIN 0x0C
#define USER_SECTION_UNWANTED 0xFFFFFFFF
/* What entry 0 is called, which is no section's: a name with index 0 is never this. */
#define USER_SECTION_NOBODYS 1

/* Win32's i386 CRITICAL_SECTION, as abi.h declares it, and what marks one that was set up. */
#define CRITICAL_SECTION_DEBUG_INFO 0x00
#define CRITICAL_SECTION_OWNING_THREAD 0x0C
#define CRITICAL_SECTION_SET_UP 4

/*
 * Who runs: one page of the kernel's behind KERNEL32's image, which every
 * program can read and none can write. The running thread's ID is there from
 * the switch to it until the next, so code in the program's ring that reads it
 * reads its own: there is one processor (ADR-1001). FS would not do, for a
 * thread's block ends where Windows 95's has fields that ours does not fill.
 * After the ID, the address of the thread's block.
 */
#define USER_RUNNING 0xBFF7F000
#define USER_RUNNING_TID 0x00
#define USER_RUNNING_BLOCK 0x04

/* How a process ends when no handler takes an event: Windows NT's code (PROVISIONAL). */
#define USER_STARTUP_CTRL_EXIT 0xC000013A

/*
 * The code's entry points, as offsets into it. Fixed rather than taken from
 * symbols, so the image builder, which is also built for the host, needs only
 * the bytes.
 */
#define USER_STARTUP_START 0x00
#define USER_STARTUP_DETACH 0x80
#define USER_STARTUP_CALLBACK_RETURN 0xE0
#define USER_STARTUP_THREAD 0x100

/*
 * KERNEL32's exports whose values come and go in registers, which no thunk
 * can serve since a thunk's first move is into EAX (ADR-165): Windows 95's
 * 16:16 pointer calls, answered as they are where no 16-bit selector exists.
 */
#define USER_STARTUP_SMAPLS 0x120
#define USER_STARTUP_SMAPLS_IP_EBP_12 0x130
#define USER_STARTUP_SUNMAPLS 0x150
#define USER_STARTUP_SUNMAPLS_IP_EBP_12 0x160
#define USER_STARTUP_UNMAPSLFIXARRAY 0x170

/*
 * Where a control event's thread hands the event to the process's handlers
 * (GenerateConsoleCtrlEvent, Ctrl+C on its console).
 */
#define USER_STARTUP_CTRL 0x180

/*
 * The exports that are code of their own, in slots after every body so that
 * a body growing moves none of them (ADR-263).
 *
 * IsBadStringPtrW, which says no string is bad, as Windows 95's does, and
 * leaves the last error as it was.
 */
#define USER_STARTUP_IS_BAD_STRING_PTR_W 0x700

/*
 * RaiseException, as KERNEL32's own code: an exception is offered to the
 * frames the thread registered at FS:[0] in its own ring, as Windows 95 offers
 * it, since a handler that takes one may never return to whoever called it
 * (ADR-247). The export only jumps to the body, which lies below it.
 */
#define USER_STARTUP_RAISE_EXCEPTION 0x710

/*
 * RtlUnwind, as KERNEL32's own code for the same reason: every frame newer
 * than the target hears it is being unwound and leaves the chain (ADR-247).
 */
#define USER_STARTUP_RTL_UNWIND 0x720

/*
 * UnhandledExceptionFilter, as KERNEL32's own code: it calls the filter
 * SetUnhandledExceptionFilter keeps, as Windows 95's does, before the
 * kernel's body says the exception went unhandled (ADR-263).
 */
#define USER_STARTUP_UNHANDLED_FILTER 0x730

/*
 * Where a fault taken in ring 3 goes on once the kernel has put its record
 * and CONTEXT below the stack it was taken on, under the dispatch's two
 * arguments (ADR-265).
 */
#define USER_STARTUP_FAULT 0x740

/*
 * DebugBreak: INT 3 and RET, so the breakpoint is the program's own exception,
 * offered to its frames (ADR-265).
 */
#define USER_STARTUP_DEBUG_BREAK 0x750

/*
 * K32Thk1632Prolog and K32Thk1632Epilog, which let go of the Win16 lock
 * around a 32-bit routine that 16-bit code called, and take it back: with no
 * such lock here, one RET is both (ADR-165).
 */
#define USER_STARTUP_THK1632 0x760

/*
 * EnterCriticalSection and LeaveCriticalSection, which call the kernel only
 * where one thread has to wait for another (ADR-1000).
 */
#define USER_STARTUP_ENTER_SECTION 0x770
#define USER_STARTUP_LEAVE_SECTION 0x800

/*
 * GetLastError, SetLastError and GetCurrentThreadId, a word of the thread's own
 * each, which it needs no kernel to read or write (ADR-1001).
 */
#define USER_STARTUP_GET_LAST_ERROR 0x880
#define USER_STARTUP_SET_LAST_ERROR 0x890
#define USER_STARTUP_GET_THREAD_ID 0x8A0

/*
 * TlsGetValue and TlsSetValue: a thread's values are in the page of its block,
 * behind what FS reaches (ADR-1001).
 */
#define USER_STARTUP_TLS_GET_VALUE 0x8B0
#define USER_STARTUP_TLS_SET_VALUE 0x8E0

/*
 * InterlockedIncrement, InterlockedDecrement and InterlockedExchange: one
 * instruction each that no other thread can come into, for there is one
 * processor.
 */
#define USER_STARTUP_INTERLOCKED_INCREMENT 0x910
#define USER_STARTUP_INTERLOCKED_DECREMENT 0x930
#define USER_STARTUP_INTERLOCKED_EXCHANGE 0x950
#define USER_STARTUP_CODE_SIZE 0x960

/* The thread block's fields the dispatch reads (kernel-abi.md section 11). */
#define SEH_TIB_EXCEPTION_LIST 0x00
#define SEH_TIB_STACK_BASE 0x04
#define SEH_TIB_STACK_LIMIT 0x08
/* And the thread's last error. */
#define THREAD_BLOCK_LAST_ERROR 0x0C
/* Past the block, in its page, the thread's value in each of the process's TLS slots. */
#define THREAD_BLOCK_TLS 0x100
#define THREAD_BLOCK_TLS_SLOTS 64
/* What both set where there is no such slot: ERROR_INVALID_PARAMETER. */
#define TLS_ERROR_NO_SLOT 87

/* Win32's i386 EXCEPTION_RECORD, as abi.h declares it. */
#define SEH_RECORD_CODE 0x00
#define SEH_RECORD_FLAGS 0x04
#define SEH_RECORD_RECORD 0x08
#define SEH_RECORD_ADDRESS 0x0C
#define SEH_RECORD_PARAMETERS 0x10
#define SEH_RECORD_INFORMATION 0x14
#define SEH_RECORD_SIZE 0x50
#define SEH_RECORD_MAX_PARAMETERS 15

/* Win32's i386 CONTEXT, the 0xCC bytes Windows 95's headers declare. */
#define SEH_CONTEXT_FLAGS 0x00
#define SEH_CONTEXT_DR0 0x04
#define SEH_CONTEXT_DR1 0x08
#define SEH_CONTEXT_DR2 0x0C
#define SEH_CONTEXT_DR3 0x10
#define SEH_CONTEXT_DR6 0x14
#define SEH_CONTEXT_DR7 0x18
#define SEH_CONTEXT_FLOAT_SAVE 0x1C
#define SEH_CONTEXT_CR0_NPX_STATE 0x88
#define SEH_CONTEXT_SEG_GS 0x8C
#define SEH_CONTEXT_SEG_FS 0x90
#define SEH_CONTEXT_SEG_ES 0x94
#define SEH_CONTEXT_SEG_DS 0x98
#define SEH_CONTEXT_EDI 0x9C
#define SEH_CONTEXT_ESI 0xA0
#define SEH_CONTEXT_EBX 0xA4
#define SEH_CONTEXT_EDX 0xA8
#define SEH_CONTEXT_ECX 0xAC
#define SEH_CONTEXT_EAX 0xB0
#define SEH_CONTEXT_EBP 0xB4
#define SEH_CONTEXT_EIP 0xB8
#define SEH_CONTEXT_SEG_CS 0xBC
#define SEH_CONTEXT_EFLAGS 0xC0
#define SEH_CONTEXT_ESP 0xC4
#define SEH_CONTEXT_SEG_SS 0xC8
#define SEH_CONTEXT_SIZE 0xCC

/* CONTEXT_i386 with its control, integer and segment registers. */
#define SEH_CONTEXT_FULL 0x00010007

/*
 * What Windows 95's RaiseException and faults hand a handler: CONTEXT_FULL
 * with the x87 state and the debug registers (Q100SEH: ContextFlags
 * 0x1001F).
 */
#define SEH_CONTEXT_RAISED 0x0001001F

#define SEH_CHAIN_END 0xFFFFFFFF

/* ExceptionFlags. */
#define SEH_NONCONTINUABLE 0x01
#define SEH_UNWINDING 0x02
#define SEH_EXIT_UNWIND 0x04
#define SEH_NESTED_CALL 0x10

/* What a handler answers (EXCEPTION_DISPOSITION). */
#define SEH_CONTINUE_EXECUTION 0
#define SEH_CONTINUE_SEARCH 1
#define SEH_NESTED_EXCEPTION 2
#define SEH_COLLIDED_UNWIND 3

/* What EnterCriticalSection raises for a structure that is no section. */
#define SEH_STATUS_ACCESS_VIOLATION 0xC0000005

/* The exceptions the dispatch raises itself, over the one a handler mishandled. */
#define SEH_STATUS_NONCONTINUABLE_EXCEPTION 0xC0000025
#define SEH_STATUS_INVALID_DISPOSITION 0xC0000026

/*
 * The code of the record Windows 95's RtlUnwind makes when it is given none:
 * the same as an invalid disposition's, not NT's STATUS_UNWIND (Q100SEH's
 * dus lines).
 */
#define SEH_STATUS_UNWIND_RECORD 0xC0000026

/*
 * What Windows 95 raises for a frame its dispatch or its unwind refuses: one
 * outside the thread's stack, or, once a frame has passed an exception on, a
 * next one that does not lie above it (Q100SEH's roles 11 and 23).
 */
#define SEH_STATUS_BAD_FRAME 0xC0000027

/*
 * Calls into the kernel that no DLL exports: IDs in a namespace of their own
 * (ADR-058), so the KERNEL32 IDs stay append-only. Their one argument, when
 * they have one, is in ECX rather than on a stack no call built.
 */
#define USER_STARTUP_SYSCALL_ENTERED 0xF000
#define USER_STARTUP_SYSCALL_CALLBACK_RETURN 0xF001
#define USER_STARTUP_SYSCALL_ATTACH_REFUSED 0xF002
#define USER_STARTUP_SYSCALL_DETACHED 0xF003
#define USER_STARTUP_SYSCALL_THREAD_RETURNED 0xF006

/*
 * UnhandledExceptionFilter's own syscall, which its code enters as a thunk
 * would once the program's filter has had its say: KERNEL32's namespace is
 * the first, so the ID is its index (k32_registry.c asserts it).
 */
#define USER_STARTUP_SYSCALL_UNHANDLED_FILTER 0x0005

/* Likewise EnterCriticalSection's and LeaveCriticalSection's, for what their own code does not
 * know. */
#define USER_STARTUP_SYSCALL_ENTER_SECTION 0x002C
#define USER_STARTUP_SYSCALL_LEAVE_SECTION 0x002D

/*
 * Not the startup code's: a test program's way of handing the CPU back to the
 * test controller, which has to allow it first (ADR-059).
 */
#define SYSCALL_CONTROLLER_YIELD 0xF004

/*
 * Any program's way of letting the next runnable thread have the CPU. With
 * none waiting it returns at once, so nothing has to allow it (ADR-060).
 */
#define SYSCALL_YIELD 0xF005

/*
 * The timer ticks since boot, in EAX. Private and for tests only: a program
 * cannot see time pass otherwise, and GetTickCount has no measured need
 * yet (ADR-061).
 */
#define SYSCALL_TICKS 0xF007

/*
 * Any program's way of waiting for another of its threads to return, the TID
 * in ECX; what it returned, or THREAD_WAIT_FAILED, comes back in EAX. The
 * precursor of WaitForSingleObject on a thread (ADR-061).
 */
#define SYSCALL_WAIT_THREAD 0xF008

/*
 * A test program's way of showing that what the kernel copied in outlives a
 * call back into the program and a block (ADR-065). ECX points at a
 * CopyProbeRequest. The kernel copies the request and the source in, calls
 * the callback if there is one, yields, and copies what it holds out to the
 * destination. Where the request names a word of the program's, the kernel
 * yields until another thread has set it, or gives up after many turns, and
 * copies out all the same. EAX comes back with the COPY_PROBE_ bits. The test
 * controller has to allow it first.
 */
#define SYSCALL_COPY_PROBE 0xF009
/* What the kernel held was copied out; the word was set before that. */
#define COPY_PROBE_COPIED 0x1U
#define COPY_PROBE_TOLD 0x2U

/*
 * A test program's way of being switched away inside the kernel, holding the
 * kernel lock, as an interrupt switches a thread whose quantum is over
 * (ADR-352). ECX is how many times; EDX is what else happens meanwhile:
 * nothing, the kernel's own space loaded, which has to come back each time,
 * or a section no switch may cut around them; or, after them, the process
 * stopped as a fault stops it, its other threads with it. EAX comes back with the
 * KERNEL_PROBE_ bits, ECX and EDX with the kernel's count of probe bodies
 * begun or ended at this one's start and end, which orders the threads'
 * probes. The test controller has to allow it first.
 */
#define SYSCALL_KERNEL_PROBE 0xF050
#define KERNEL_PROBE_PLAIN 0U
#define KERNEL_PROBE_FOREIGN_SPACE 1U
#define KERNEL_PROBE_NO_SWITCH 2U
#define KERNEL_PROBE_STOP 3U
/* The lock held after every turn; the space loaded before each turn loaded after it; a switch made.
 */
#define KERNEL_PROBE_HELD 0x1U
#define KERNEL_PROBE_SPACE_KEPT 0x2U
#define KERNEL_PROBE_SWITCHED 0x4U

/*
 * EnterCriticalSection's own code waits for its turn at a section that another
 * thread has, and LeaveCriticalSection's hands one on that others want
 * (ADR-1000). EDX is the section's name. EAX comes back from the first as 0
 * where the name is no section of the process's, and as 1 once the section is
 * the caller's to take. No other register changes.
 */
#define SYSCALL_SECTION_WAIT 0xF150
#define SYSCALL_SECTION_NEXT 0xF151

/*
 * USER32's own code asks the kernel what DispatchMessageA should call: ECX
 * points at the program's MSG, and EAX comes back as the window procedure or
 * TIMERPROC to call in ring 3, or 0 for nothing (ADR-072). A kernel without
 * the GUI refuses it.
 */
#define SYSCALL_DISPATCH_TARGET 0xF00A

/*
 * A test program's way of making a GUI operation break its synchronization
 * class: a query that blocks. The gateway has to stop the kernel there
 * (ADR-072). The test controller has to allow it first.
 */
#define SYSCALL_GUI_CLASS_PROBE 0xF00B

/*
 * The window procedure of a system class, BUTTON or STATIC, entered from its
 * ring 3 stub in USER32's own code: ECX names the class, and the four
 * arguments are on the stack above the return address, as they are for an
 * export. EAX comes back as the procedure's answer. A kernel without the GUI
 * refuses it.
 */
#define SYSCALL_CLASS_PROCEDURE 0xF00C

/*
 * IsDialogMessageA's part in the kernel, entered from USER32's own code: ECX
 * is the dialog and EDX the program's MSG; EAX comes back 0 when the message
 * is not the dialog's, 1 when the dialog took it, 2 when USER32's code is to
 * dispatch it (ADR-098). A kernel without the GUI refuses it.
 */
#define SYSCALL_DIALOG_MESSAGE 0xF00D

/*
 * A console's view hands the console a key its window retrieved: ECX is the
 * view's handle to the console's input and EDX the program's MSG; EAX comes
 * back 1 when the console took the key, 0 when it was not one to take
 * (ADR-171). Only the console's viewer may make it. A kernel without the GUI
 * refuses it.
 */
#define SYSCALL_CONSOLE_KEY 0xF00E

/*
 * INIT.EXE's reads of the kernel log: ECX is init's buffer and EDX its size,
 * and EAX comes back as the bytes copied, at most 128, once there is anything
 * logged since its last read (ADR-174). Only init may make it.
 */
#define SYSCALL_INIT_LOG_READ 0xF00F

/*
 * A line of INIT.EXE's, added to the kernel log as "INIT: " and the text: ECX
 * is the text and EDX its length; it ends at a CR or LF or after 128 bytes.
 * EAX is 1, or 0 when the text could not be read. Only init may make it.
 */
#define SYSCALL_INIT_LOG_WRITE 0xF010

/*
 * INIT.EXE's shut down: every other process ends as TerminateProcess ends it,
 * and init then exits itself. Only init may make it.
 */
#define SYSCALL_INIT_END_OTHERS 0xF011

/*
 * INIT.EXE mounts a drive a server offers (ADR-183): ECX is the letter, and
 * EAX comes back 0 once it is mounted, ERROR_INVALID_DRIVE when no server
 * offers it, or the error the mount met. It waits for the server's answer.
 * Only init may make it.
 */
#define SYSCALL_INIT_MOUNT 0xF012

/*
 * INIT.EXE unmounts a drive, everything open on it closed and written first
 * (ADR-183): ECX is the letter, EAX as for a mount. Only init may make it.
 */
#define SYSCALL_INIT_UNMOUNT 0xF013

/*
 * INIT.EXE waits for a component of the boot's list to end after it was
 * ready (ADR-184): ECX is init's buffer and EDX its size, and EAX comes back
 * as the length of the component's name, copied there, or 0 once the machine
 * shuts down (0xF011), which also lets a waiter go. An end a restart caused
 * is not told. Only init may make it.
 */
#define SYSCALL_INIT_WAIT_END 0xF014

/*
 * INIT.EXE starts one of the boot's list's components again, with every one
 * that calls it (ADR-184): ECX is the component's name and EDX its length.
 * EAX comes back 0 once each is ready, 1 for a name the list lacks, 2 for one
 * that could not start or ended first, 3 for one that was not ready in time.
 * Only init may make it.
 */
#define SYSCALL_INIT_RESTART 0xF015

/*
 * INIT.EXE takes the registry to keep it on C: (ADR-192): ECX is init's
 * buffer and EDX its size. EAX comes back as the bytes its records take
 * (forever95/registry_records.h), copied there when they fit, or 0 when the
 * buffer could not be written; EDX as the registry's generation then. It
 * never waits. Only init may make it.
 */
#define SYSCALL_INIT_REGISTRY_SNAPSHOT 0xF016

/*
 * INIT.EXE waits for the registry to change (ADR-192): ECX is the generation
 * it last saved. EAX comes back at once as the registry's generation when it
 * is another, or when RegFlushKey asked for a write since the last answer,
 * which sets bit 31; else when either happens, and as 0 once the machine
 * shuts down (0xF011). Only init may make it.
 */
#define SYSCALL_INIT_REGISTRY_WAIT 0xF017

/*
 * INIT.EXE asks how its shell's session ended (ADR-203). EAX comes back as
 * INIT_SESSION_NOT_ENDED when the shell ended by itself, else as how
 * ExitWindowsEx ended the session, which is then forgotten. It never waits.
 * Only init may make it.
 */
#define SYSCALL_INIT_SESSION_END 0xF018

/*
 * Its answers: to start the shell again, to shut down, to restart the
 * machine, or to restart it into the DOS that F95 started the kernel from,
 * which init marks for F95 first (ADR-450).
 */
#define INIT_SESSION_NOT_ENDED 0U
#define INIT_SESSION_LOG_OFF 1U
#define INIT_SESSION_SHUT_DOWN 2U
#define INIT_SESSION_RESTART 3U
#define INIT_SESSION_RESTART_DOS 4U

/*
 * The Recycle Bin's verbs, which Explorer reaches through SHELL32's bin folder
 * and a shell here through these (ADR-229). Any program may make them.
 *
 * What the bin holds: ECX is a buffer and EDX its size, filled with a
 * 280-byte item for each file of every drive's bin (its original path, 260
 * bytes; its drive, A: 0; its n in D<drive><n>; its deletion FILETIME; its own
 * size) as far as they fit. EAX comes back as how many files there are.
 */
#define SYSCALL_SHELL_BIN_LIST 0xF019

/*
 * Files of the bin put back, deleted for good, or every file of it deleted:
 * ECX is a request (the window that owns the boxes; how many files; each by
 * its drive and n, 64 at most), or for an Empty the owner alone. EAX comes
 * back as 0, ERROR_CANCELLED when a box said No, ERROR_BUSY while another of
 * these or SHFileOperationA runs, or the error a file met.
 */
#define SYSCALL_SHELL_BIN_RESTORE 0xF01A
#define SYSCALL_SHELL_BIN_DELETE 0xF01B
#define SYSCALL_SHELL_BIN_EMPTY 0xF01C

/*
 * SHELL.EXE's PROGMAN server's AddItem (ADR-230): ECX points at the link's
 * path, its target, arguments, working directory and icon (260 bytes each),
 * then the icon's index, the show command and the hot key; the link is
 * written with the target's facts as SHAddToRecentDocs gathers them. EAX
 * comes back as 0 or the error the target or the file met.
 */
#define SYSCALL_SHELL_ITEM_LINK 0xF01D

/*
 * The methods of the IMalloc SHGetMalloc gives (ADR-241), from SHELL32's own
 * code: ECX the block (or Alloc's size), EDX Realloc's size or the place
 * QueryInterface writes; EAX comes back as the method's answer. The process
 * heap is the allocator's, as #195 SHFree's.
 */
#define SYSCALL_SHELL_MALLOC_ALLOC 0xF01E
#define SYSCALL_SHELL_MALLOC_REALLOC 0xF01F
#define SYSCALL_SHELL_MALLOC_FREE 0xF020
#define SYSCALL_SHELL_MALLOC_SIZE 0xF021
#define SYSCALL_SHELL_MALLOC_QUERY 0xF022

/*
 * A method of one of the shell's folders (ADR-663), and one of the list a
 * folder gives of what it holds, from SHELL32's own code: ECX the method's
 * number in its table (SHELL32_FOLDER_METHODS, SHELL32_LIST_METHODS), EDX the
 * address of its arguments, the object the first; EAX comes back as its
 * answer.
 */
#define SYSCALL_SHELL_FOLDER 0xF0D0
#define SYSCALL_SHELL_FOLDER_LIST 0xF0D1

/*
 * The thread that ExitWindowsDialog leaves behind to ask every window whether
 * the session may end (ADR-828), from SHELL32's own code: ECX how it is to
 * end, an INIT_SESSION_* value. It comes back where a window said no, and at
 * once, with nobody asked, for what is no way to end one here; otherwise the
 * process ends with the others.
 */
#define SYSCALL_SHELL_END_SESSION 0xF120

/*
 * The end of an exception no frame took, the code in ECX and the record in
 * EDX: the process ends with -1, as Windows 95's base frame ends it, with
 * USER_EXCEPTION's line (ADR-247, ADR-263).
 */
#define SYSCALL_SEH_UNHANDLED 0xF023

/*
 * A system DLL of our own in ring 3 reached a stub, the "DLL!name" in ECX
 * (ADR-251): the kernel logs `DLL_STUB: DLL!name`, and the stub answers its
 * failure. Any process may say so; the DLL says it once per name.
 */
#define SYSCALL_DLL_STUB 0xF024

/*
 * Execution goes on from the CONTEXT ECX points at, every register it names,
 * its segment registers included, which no code in ring 3 can load all of
 * (ADR-264). The call does not come back.
 */
#define SYSCALL_SEH_CONTINUE 0xF025

/*
 * A process's own descriptor table (ADR-267). SYSCALL_LDT_SET's ECX points at
 * the first entry's selector (the table bit set, its RPL ignored) and a count,
 * the descriptors following them; EAX comes back 0 with every one in its
 * entry, or with none in and ERROR_INVALID_PARAMETER (a descriptor ldt_check
 * refuses, or entries past the 8192nd), ERROR_NOT_ENOUGH_MEMORY or
 * ERROR_NOACCESS. SYSCALL_LDT_CLEAR empties ECX's entry and the EDX - 1 after
 * it, those the table has, and EAX comes back 0.
 */
#define SYSCALL_LDT_SET 0xF026
#define SYSCALL_LDT_CLEAR 0xF027

/*
 * A fault taken where CS or SS is not flat is delivered on the flat stack a
 * word of the thread block's page names, below that address: 0, or anything
 * outside the stack the kernel made for the thread, names none, and such a
 * fault ends the process (ADR-268). FS reaches only the block's first 16
 * bytes, so a VM host writes the word at its linear address, which
 * SYSCALL_FLAT_STACK_FIELD answers in EAX.
 */
#define THREAD_FLAT_STACK_OFFSET 0xFFCU
#define SYSCALL_FLAT_STACK_FIELD 0xF028

/*
 * The program a VM host was started for (ADR-269): its kind, the address of
 * its whole file, copied read-only into the host's arena, and the file's
 * size, written at ECX; EAX comes back 1, or 0 for a process that hosts none.
 */
#define SYSCALL_FOREIGN_PROGRAM 0xF029

/*
 * A boot module's whole file, for a VM host (ADR-540): a 16-bit program's
 * library that no drive has, as the catalog answers for a PE program's
 * (ADR-200). ECX points at three words: the module's name, a string, then a
 * buffer and its size. EAX comes back with the module's size, the bytes
 * copied into the buffer only when it holds them all, so a host asks with no
 * buffer first; 0 for no module of that name, a module of no bytes, or a
 * caller that hosts no program. APP.EXE names the boot's program, as it does
 * for every lookup in the catalog.
 */
#define SYSCALL_BOOT_MODULE 0xF090

/*
 * A drive's disk beneath its partitions (ADR-602), which Windows 95 gives a
 * program no way to: its size, and the sectors that no partition has, the
 * partition record's above all. What is in the drive's volume is VWIN32's
 * (kernel32/vwin32.c). ECX points at five words: the operation, the drive's
 * letter in capitals, the first sector from the disk's start, how many, 65535
 * at most, and the address they go to or come from. EAX comes back 0 or a
 * Win32 error: 15 for a letter with no hard disk, 5 for a sector in a
 * partition, whatever its type, 27 for one past the disk's end, and 19 for a
 * write by a program that has not locked the drive at level 0. The next
 * requests go by a new record at once, and the drive is mounted again when
 * the lock goes.
 *
 * The information is eight words at the address, the sectors not looked at:
 * the disk's sectors; its first FAT partition's first sector, its size and its
 * record's type byte, all 0 for a disk with none; 1 while a volume is
 * mounted; the number a PC's BIOS would know the disk by, from 80h; and the
 * heads and the sectors a track that BIOS gives it, which a partition record
 * counts by.
 */
#define SYSCALL_DISK 0xF0B0
#define DISK_CALL_INFORMATION 0
#define DISK_CALL_READ 1
#define DISK_CALL_WRITE 2

/*
 * The calling process's own low megabyte, for real-mode code (ADR-271): user
 * pages over linear 0 to 1 MiB, zeroed when first given. EAX comes back 0, as
 * it does for a process that has it already, or ERROR_NOT_ENOUGH_MEMORY.
 */
#define SYSCALL_LOW_MEGABYTE 0xF02A

/*
 * Real-mode code in virtual-8086 mode until it needs its host (ADR-270).
 * ECX points at a 64-byte block: the guest's EAX, EBX, ECX, EDX, ESI, EDI,
 * EBP, ESP, EIP and EFLAGS, then CS, SS, DS, ES, FS and GS as words, then the
 * vector, error code and address of what ended the run. It comes back with
 * the registers as the run left them, and EAX with what ended it: nothing,
 * with no low megabyte or a run already going; a software interrupt, its
 * vector given and IP past it; a port, its number in the address and IP at
 * the instruction; HLT, IP past it; or any other fault, as it was raised, a
 * page fault's address given. EFLAGS' IF is the guest's own, which the
 * monitor keeps: CLI, STI, PUSHF, POPF and IRET never reach the host. TF in
 * EFLAGS is the host's own (ADR-348): the run ends after the first instruction
 * that is not one of those, as a fault of vector 1. The guest does not see it
 * in what it pushes, and the block does not get it back.
 */
#define SYSCALL_VM86_RUN 0xF02B
#define VM86_EVENT_NOT_RUN 0U
#define VM86_EVENT_INTERRUPT 1U
#define VM86_EVENT_PORT 2U
#define VM86_EVENT_HALT 3U
#define VM86_EVENT_FAULT 4U
#define VM_HOST_PROGRAM_DOS 1U
#define VM_HOST_PROGRAM_COM 2U
#define VM_HOST_PROGRAM_NE 3U
#define VM_HOST_PROGRAM_BATCH 4U
#define VM_HOST_PROGRAM_PIF 5U

/*
 * How the calling process got its console (ADR-272), in EAX: none, its
 * parent's, or its own, made for it at its start or by AllocConsole, with
 * CONSOLE_ORIGIN_WINDOW added when that console has a window. A DOS host
 * keeps a window that is its own once its program has ended, and leaves
 * its parent's console as it found it (W1 §8).
 */
#define SYSCALL_CONSOLE_ORIGIN 0xF02C
#define CONSOLE_ORIGIN_NONE 0U
#define CONSOLE_ORIGIN_PARENT 1U
#define CONSOLE_ORIGIN_OWN 2U
#define CONSOLE_ORIGIN_WINDOW 0x100U

/*
 * SYSCALL_VM86_RUN with a deadline (ADR-303): EDX a time on GetTickCount's
 * clock. A time already past ends the run before its first instruction;
 * otherwise it ends at the first return to the guest after it, a tick's or
 * an instruction's the monitor did, as VM86_EVENT_STOPPED with the registers
 * as left, IP at the next instruction, and VM86_STOPPED_DEADLINE in the
 * vector. With VM86_EFLAGS_WINDOW in the block's EFLAGS, the run also ends,
 * VM86_STOPPED_WINDOW, when the guest turns its interrupts on: past a POPF or
 * IRET that does, and one instruction past an STI, as a processor takes an
 * interrupt then. The bit is never in the flags the guest sees, nor in those
 * the block gets back. The guest's NT is kept as its IF is.
 */
#define SYSCALL_VM86_RUN_TIMED 0xF02D
#define VM86_EVENT_STOPPED 5U
#define VM86_STOPPED_DEADLINE 1U
#define VM86_STOPPED_WINDOW 2U
#define VM86_EFLAGS_WINDOW 0x100000U

/*
 * A VM host's protected-mode code (ADR-334), through the process's own
 * descriptor table. ECX points at SYSCALL_VM86_RUN's block, its registers
 * taken whole, EDX is the deadline as SYSCALL_VM86_RUN_TIMED's. It ends as
 * VM86_EVENT_FAULT at the first fault, as the processor raised it and at the
 * instruction: INT n is vector 13 with error n * 8 + 2, and a port, CLI, STI
 * and HLT vector 13 with error 0; or as VM86_EVENT_STOPPED at the deadline. A
 * CS or SS that cannot be loaded is a fault before the first instruction, and
 * a data selector that cannot is null. EFLAGS' IF is not looked at, and comes
 * back clear: it is on while the code runs, and the flag its program sees is
 * the host's to keep.
 */
#define SYSCALL_PROTECTED_RUN 0xF033

/*
 * What a DOS program's video memory is (ADR-358): the 64 KB at A0000h of the
 * calling process's low megabyte. ECX is a handle to a PAGE_READWRITE mapping
 * and EDX the offset in it, a whole page's first byte, that A0000h is from
 * now on; what lies past the mapping's end is not there. The mapping stays for
 * as long as it shows, its handles and views gone or not; writes so are no
 * view's, and reach no file. With VIDEO_WINDOW_CLOSED none of the 64 KB is
 * there, and each access of the program ends its run as a page fault.
 * VIDEO_WINDOW_OWN gives the megabyte its own pages back, as they were. EAX
 * comes back TRUE, or FALSE with nothing changed: another handle or offset, or
 * no low megabyte.
 */
#define SYSCALL_VIDEO_WINDOW 0xF034
#define VIDEO_WINDOW_CLOSED 0U
#define VIDEO_WINDOW_OWN 0xFFFFFFFFU

/*
 * A DOS host's console text, to the console's serial mirror as WriteConsoleA
 * would send it, but not drawn (ADR-306): the host draws the screen from its
 * program's video memory itself. ECX points at three words: the console
 * output handle, the bytes' address and their count. EAX comes back TRUE, or
 * FALSE for a handle that names no console output or bytes it cannot read.
 */
#define SYSCALL_CONSOLE_MIRROR 0xF030

/*
 * A DOS host's raw keys (ADR-308), kept apart from the console's input queue.
 * 0xF02E: ECX the caller's handle to its console's input, EDX 1 to take the
 * console's raw keys or 0 to give them back; EAX TRUE, or FALSE for a
 * console the caller is not attached to, or keys it did not take. 0xF02F:
 * the console's viewer offers a key, ECX its handle to the console's input
 * and EDX the INPUT_RECORD's address, or 0 to ask only whether a DOS host
 * takes them; EAX 1 when it does, 0 when the viewer keeps the key. 0xF031:
 * the host reads what was offered, oldest first, without waiting: ECX points
 * at three words, the handle, the records' address and how many fit; EAX
 * comes back as how many were copied.
 */
#define SYSCALL_CONSOLE_RAW 0xF02E
#define SYSCALL_CONSOLE_RAW_KEY 0xF02F
#define SYSCALL_CONSOLE_RAW_READ 0xF031

/*
 * What a DOS host tells its console's window (ADR-320): one word a console
 * keeps. ECX is the caller's handle to the console's input. From a program
 * of the console, EDX is the word to leave and EAX comes back TRUE; from the
 * console's viewer, EAX comes back as the word last left, 0 when none was,
 * or as CONSOLE_HOST_GONE once the console has ended and its owner gone
 * (ADR-322); from anyone else, and for a handle that names no console's
 * input, EAX is 0 and nothing is left.
 */
#define SYSCALL_CONSOLE_HOST 0xF032
/* A word no program leaves: the hosts' own are 0 to 3 (programs/include/console_host.h). */
#define CONSOLE_HOST_GONE 4U

/*
 * A window made system-modal, or none (ADR-294), as Windows 95's hard-error
 * boxes are: while one is, a pointer record outside it reaches no window,
 * keys go to it, and the switching keys do not switch; destroying it, or its
 * process's end, ends it. ECX: a window of the caller's process, 0 for none,
 * or SYSTEM_MODAL_ASK to change nothing. EAX: the system-modal window before,
 * 0 for none; a window not the caller's changes nothing and answers 0.
 */
#define SYSCALL_SYSTEM_MODAL 0xF040
#define SYSTEM_MODAL_ASK 0xFFFFFFFFU

/*
 * The wave device (ADR-386): WINMM's way to the sound card, through the audio
 * server. ECX is the operation, EDX and EBX its arguments; EAX comes back as
 * a WAVE_ result and EDX as the operation's value, where it has one. Only the
 * process that opened the device uses it, until it closes it or ends.
 *   WAVE_OP_DEVICES: EDX the output devices, 0 or 1.
 *   WAVE_OP_OPEN: EDX the stream's channels, its sDDF format << 8 and its
 *     sDDF rate << 16; EDX the slots the stream's samples are copied into,
 *     and the bytes a slot holds << 16. A write waits only for slots, so a
 *     writer that never asks for more than are free never waits.
 *   WAVE_OP_WRITE: EDX the samples, EBX their bytes; EDX the buffer's id,
 *     counted from 1 for each open.
 *   WAVE_OP_WAIT: EDX where the ids of finished buffers go, in the order
 *     they finished, EBX room for how many; it waits until one has finished
 *     or the device is reset, closed or gone; EDX how many it wrote.
 *   WAVE_OP_RESET: every buffer back, finished, the stream kept.
 *   WAVE_OP_CLOSE: every buffer back, then the stream released.
 *   WAVE_OP_PAUSE: the stream stopped where it is, its buffers kept.
 *   WAVE_OP_RESTART: a paused stream playing on.
 *   WAVE_OP_POSITION: EDX the bytes played since the open or the last
 *     reset: every piece the driver has answered, whole.
 *   WAVE_OP_CAPS: EDX where three values go: the stream's sDDF rates and
 *     formats, a bit each (their low 32), and its channels, the least and
 *     the most << 8. Any process may ask, holding the device or not.
 */
#define SYSCALL_WAVE 0xF041
#define WAVE_OP_DEVICES 0U
#define WAVE_OP_OPEN 1U
#define WAVE_OP_WRITE 2U
#define WAVE_OP_WAIT 3U
#define WAVE_OP_RESET 4U
#define WAVE_OP_CLOSE 5U
#define WAVE_OP_PAUSE 6U
#define WAVE_OP_RESTART 7U
#define WAVE_OP_POSITION 8U
#define WAVE_OP_CAPS 9U

/*
 * The FM chip (ADR-729): WINMM's way to it, and one day a DOS program's.
 * ECX is the operation, EDX and EBX its arguments; EAX comes back as an FM_
 * result and EDX as the operation's value, where it has one. One process at a
 * time holds the chip, until it closes it or ends; one that ends leaves it
 * silent.
 *   FM_OP_VOICES: EDX the voices of the chip, 9 or 18. Any process may ask.
 *   FM_OP_OPEN: the chip is the caller's: a YM3812 until the caller switches
 *     an OPL3's own mode on, every voice silent.
 *   FM_OP_WRITE: EDX where register writes are, a dword each, the register's
 *     number << 8 and its value; EBX how many; EDX how many of them there was
 *     room for. It never waits: the others are the caller's to give again.
 *   FM_OP_CLOSE: the chip is free once it has played what it was given.
 */
#define SYSCALL_FM 0xF0F0
#define FM_OP_VOICES 0U
#define FM_OP_OPEN 1U
#define FM_OP_WRITE 2U
#define FM_OP_CLOSE 3U

/*
 * DirectSound's buffers (ADR-492; DSOUND.DLL's): 0xF070, ECX the operation.
 * A buffer is the program's own memory, which the kernel copies from for the
 * audio server while it plays, and a status area of its own, which the
 * kernel writes; nothing is mapped.
 *   SOUND_BUFFER_OP_MAKE: EDX where a SoundBufferPlace is, three dwords: the
 *     samples, their bytes, and the status area, whose address names the
 *     buffer from then on. SOUND_BUFFER_NO_DEVICE with no device to play on.
 *   SOUND_BUFFER_OP_SET: EDX the buffer, EBX its SoundBufferSettings, eight
 *     dwords: the format's rate, channels and bits; SOUND_BUFFER_STOP, _ONCE,
 *     _LOOP or _PLAY_KEPT, the state the buffer is in now, which may have
 *     ended since the program looked; the read position, or
 *     SOUND_BUFFER_POSITION_KEPT; the volume
 *     and the pan in hundredths of a decibel; the frequency, 0 for the
 *     format's rate. What the mixer does not take is SOUND_BUFFER_BAD_FORMAT.
 *   SOUND_BUFFER_OP_GIVE: EDX the buffer: forgotten.
 * A program's buffers go with it at its end. The status area is four dwords:
 * a sequence, odd while the kernel writes the rest; the read position in
 * bytes; the state, SOUND_BUFFER_STOP, _ONCE or _LOOP; and the settings'
 * generation, moved by every SOUND_BUFFER_OP_SET. A program reads them
 * between two equal even sequences.
 */
#define SYSCALL_SOUND_BUFFER 0xF070
#define SOUND_BUFFER_OP_MAKE 0U
#define SOUND_BUFFER_OP_SET 1U
#define SOUND_BUFFER_OP_GIVE 2U
#define SOUND_BUFFER_OK 0U
#define SOUND_BUFFER_NO_DEVICE 1U
#define SOUND_BUFFER_NO_MEMORY 2U
#define SOUND_BUFFER_NOT_FOUND 3U
#define SOUND_BUFFER_BAD_FORMAT 4U
#define SOUND_BUFFER_BAD_POINTER 5U
#define SOUND_BUFFER_BAD_CALL 6U
#define SOUND_BUFFER_STOP 0U
#define SOUND_BUFFER_ONCE 1U
#define SOUND_BUFFER_LOOP 2U
#define SOUND_BUFFER_POSITION_KEPT 0xFFFFFFFFU
#define SOUND_BUFFER_PLAY_KEPT 0xFFFFFFFFU
/* The mixer's rates (components/audio/mixer.h), and DirectSound's volume and pan. */
#define SOUND_BUFFER_RATE_MIN 4000U
#define SOUND_BUFFER_RATE_MAX 48000U
#define SOUND_BUFFER_VOLUME_MIN (-10000)
#define SOUND_BUFFER_PAN_MAX 10000
/* DirectSound's largest buffer (DSBSIZE_MAX). */
#define SOUND_BUFFER_BYTES_MAX 0x0FFFFFFFU
#define SOUND_BUFFER_STATUS_BYTES 16U

/*
 * The network, for WSOCK32.DLL (ADR-702): ECX is one of the calls
 * forever95/net_call.h has, EDX where the program keeps its structure. EAX is
 * 0, a NET_ERROR_*, or one of that header's own answers.
 */
#define SYSCALL_NETWORK 0xF0E0

/*
 * Milliseconds since the machine started, to the millisecond, for WINMM's
 * timeGetTime (ADR-389): the ticks and channel 0's count within the tick. EAX
 * is the time; it wraps after 49.7 days, as Windows 95's does.
 */
#define SYSCALL_TIME_MS 0xF042

/*
 * System sounds' helper, MMTASK.EXE (ADR-390). ECX: SYSTEM_SOUNDS_REGISTER
 * makes the caller the helper, unless another process is; SYSTEM_SOUNDS_WAIT
 * waits for the next request: EDX its kind, a MessageBeep type or
 * SYSTEM_SOUND_BEEP. EAX is a SYSTEM_SOUNDS_ result.
 */
#define SYSCALL_SYSTEM_SOUNDS 0xF043
#define SYSTEM_SOUNDS_REGISTER 0U
#define SYSTEM_SOUNDS_WAIT 1U
#define SYSTEM_SOUNDS_OK 0U
#define SYSTEM_SOUNDS_TAKEN 1U

/*
 * An exclusive DirectDraw program's screen (ADR-415; DDRAW.DLL's): 0xF044
 * takes or gives back the screen for a window of the caller's (ECX the window,
 * EDX the DDSCL word: DDSCL_EXCLUSIVE takes, without it gives back); 0xF045 sets
 * the screen's mode (ECX width, EDX height, EBX 8, 16 or 32 bits; all 0 puts the
 * desktop's back); 0xF046 makes or frees the buffers (ECX how many, 0 frees; EDX
 * a DisplayBuffersAnswer to fill); 0xF047 shows a buffer, or a rectangle of the
 * one shown (ECX the buffer, EDX a RECT or 0 for all of it), and returns once it
 * is on the screen. EAX is a DISPLAY_CALL_ answer. The answer is ten dwords:
 * format, width, height, pitch, count, four buffers' addresses, then the
 * state word's address (exclusive.c's DisplayBuffersAnswer). The word at its
 * state is (generation << 1) | held: a new generation means the buffers were
 * lost, held that the screen is the owner's. 0xF048 answers the card's memory
 * in bytes, as its BIOS says, or 0 when no display server knows it: what
 * DirectDraw counts as video memory.
 */
#define SYSCALL_DISPLAY_EXCLUSIVE 0xF044
#define SYSCALL_DISPLAY_MODE 0xF045
#define SYSCALL_DISPLAY_BUFFERS 0xF046
#define SYSCALL_DISPLAY_PRESENT 0xF047
#define SYSCALL_DISPLAY_MEMORY 0xF048
/*
 * What the bytes of the caller's 256-colour buffers show, ECX the address of
 * 256 colours, 0x00RRGGBB (DDRAW.DLL's palettes): seen at once, not waited for.
 * EAX is a DISPLAY_CALL_ answer.
 */
#define SYSCALL_DISPLAY_COLOURS 0xF130
/*
 * What of a window's client no other window covers now, for DDRAW.DLL's
 * clippers: ECX the window, EDX where its rectangles go, in screen
 * coordinates, EBX how many there is room for. EAX is how many there are, of
 * which no more than EBX are written, or DISPLAY_VISIBLE_NONE for no window or
 * a place that cannot be written.
 */
#define SYSCALL_DISPLAY_VISIBLE 0xF131
#define DISPLAY_VISIBLE_NONE 0xFFFFFFFFU
#define DISPLAY_CALL_DONE 0U
#define DISPLAY_CALL_NOT_LISTED 1U
#define DISPLAY_CALL_NOT_OWNER 2U
#define DISPLAY_CALL_NOT_IN_FRONT 3U
#define DISPLAY_CALL_NO_MEMORY 4U
/* 0xF047's buffer for the desktop: GDI's drawing seen (FlipToGDISurface), the buffers kept. */
#define DISPLAY_PRESENT_DESKTOP 0xFFFFFFFFU
#define DISPLAY_DDSCL_NOWINDOWCHANGES 0x0004U
#define DISPLAY_DDSCL_EXCLUSIVE 0x0010U

#define SYSTEM_SOUNDS_NOT_HELPER 2U
#define WAVE_OK 0U
#define WAVE_NO_DEVICE 1U
#define WAVE_BUSY 2U
#define WAVE_BAD_FORMAT 3U
#define WAVE_NOT_OPEN 4U
#define WAVE_BAD_POINTER 5U
#define WAVE_BAD_CALL 6U

#define FM_OK 0U
#define FM_NO_DEVICE 1U
#define FM_BUSY 2U
#define FM_NOT_OPEN 3U
#define FM_BAD_POINTER 4U
#define FM_BAD_CALL 5U

#ifdef __cplusplus
}
#endif

#endif /* _USER_STARTUP_H_ */
