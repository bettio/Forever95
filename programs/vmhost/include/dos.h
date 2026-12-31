/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VMHOST_DOS_H_
#define _VMHOST_DOS_H_

/*
 * DOS, as the VM host gives it to a real-mode program (ADR-273): the low
 * megabyte laid out as Windows 95 lays a DOS box's (Q101DOSV), and a .COM
 * or MZ program loaded into it. Pure: guest memory only through the CPU
 * interface, no Windows call, no C runtime.
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Where Windows 95's DOS box had them (Q101DOSV; PROVISIONAL, one sample). */
#define DOS_ENVIRONMENT_SEGMENT 0x1001U
#define DOS_PARENT_PSP 0x0A72U
#define DOS_MEMORY_TOP 0xA000U

/* Where the host's own stubs are: vector n's default is DOS_STUB_SEGMENT:2n. */
#define DOS_STUB_SEGMENT 0xF000U

/* A PC's one IRET for every vector nobody serves, in the same segment. */
#define DOS_UNUSED_HANDLER 0xFF53U

typedef enum
{
    DosLoadOk,
    /* A .COM past FF00h bytes, or an MZ wanting more than there is. */
    DosLoadTooBig,
    /* An MZ header that does not describe its file. */
    DosLoadBadHeader,
    /* Guest memory that could not be written. */
    DosLoadNoMemory,
    /* The program's file could not be read. */
    DosLoadUnreadable
} dos_load_error_t;

/* A program as its host has it. */
typedef struct
{
    const uint8_t *image;
    uint32_t image_size;
    bool mz;
    /* Its tail, leading space kept, at most COMMAND_TAIL_MAX characters. */
    const char *tail;
    /* "NAME=value" strings, each with its NUL, ended by an empty one. */
    const char *environment;
    /* Its path, as its environment's end names it. */
    const char *path;
} DosProgram;

/* Where a program was put, and its first registers. */
typedef struct
{
    uint16_t psp;
    GuestRegs regs;
} DosLoaded;

/*
 * A program's file, read a piece at a time: the copy the kernel gave the
 * host of the program it was started for, or a DOS file EXEC names.
 */
typedef struct
{
    /* Copy @p size bytes from @p offset of the file: false past its end, or when the read fails. */
    bool (*read)(void *context, uint32_t offset, uint8_t *bytes_out, uint32_t size);
    void *context;
    uint32_t size;
} DosImage;

/* What a program needs past its PSP, in paragraphs, as its file says. */
typedef struct
{
    /* A .COM's whole file, or an MZ's module. */
    uint32_t image;
    /* An MZ's paragraphs past its module, at least and at most; a .COM gets all there is. */
    uint16_t minimum;
    uint16_t maximum;
} DosNeeds;

#define DOS_HANDLES 20U
#define DOS_FCB_SIZE 16U
#define DOS_TAIL_SIZE 128U

/* What a PSP holds that is its program's own (ADR-323). */
typedef struct
{
    /* The paragraph after the program's memory, its parent's PSP and its environment's segment. */
    uint16_t top;
    uint16_t parent;
    uint16_t environment;
    /* INT 22h's, 23h's and 24h's handlers when the program started, segment in the high word. */
    uint32_t terminate;
    uint32_t control_c;
    uint32_t critical;
    uint8_t handles[DOS_HANDLES];
    /* The file control blocks at 5Ch and 6Ch. */
    uint8_t fcbs[2][DOS_FCB_SIZE];
    /* The tail at 80h as DOS keeps it: its count, its text, then CR. */
    uint8_t tail[DOS_TAIL_SIZE];
} DosPsp;

/* The system's searches that are lent to the program's (dos_searches.c). */
#define DOS_SEARCHES 8U
/* The longest path a call reads, its NUL included. */
#define DOS_PATH_SIZE 128U

/* A name a search found, as DOS's DTA shows it: the short name in capitals. */
typedef struct
{
    uint8_t attributes;
    uint16_t time;
    uint16_t date;
    uint32_t size;
    char name[13];
} DosFound;

/* One of the system's searches, lent to one of the program's: what that one's record says. */
typedef struct
{
    /* 0 for none. */
    uint32_t search;
    uint16_t id;
    uint16_t folder;
    uint16_t entry;
    /* The count of uses when it was last used. */
    uint32_t used;
} DosLent;

typedef struct DosFolders DosFolders;

/* A volume's serial number, its label ("" for none) and its file system's name, for 440Dh 0866h. */
typedef struct
{
    uint32_t serial;
    char label[12];
    char file_system[9];
} DosVolume;

/* A DOS handle's host file for a Windows program it starts: CON's is the host's own, NUL's opened.
 */
#define DOS_HOST_CON 0U
#define DOS_HOST_NUL 0xFFFFFFFFU

/* A Windows program a DOS program starts with EXEC (ADR-324). */
typedef struct
{
    const char *path;
    const char *command_line;
    /* The environment's strings, each with its NUL, then the NUL that ends them. */
    const char *environment;
    /* A console program, which its starter waits for in its window. */
    bool console;
    /* The host's files behind the program's handles 0 to 2 (DOS_HOST_CON, DOS_HOST_NUL or a file).
     */
    uint32_t handles[3];
} DosWindowsStart;

/* What a drive's letter names. */
typedef enum
{
    DosDriveNone,
    DosDriveRemovable,
    DosDriveFixed,
    /* One that another file system than DOS's own serves: a CD-ROM drive. */
    DosDriveForeign,
} dos_drive_t;

/* A drive's space, before 36h fits it to DOS's words. */
typedef struct
{
    uint32_t sectors_per_cluster;
    uint32_t bytes_per_sector;
    uint32_t free_clusters;
    uint32_t total_clusters;
} DosSpace;

typedef struct
{
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t weekday;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    uint8_t hundredths;
} DosTime;

/* The system behind DOS: what the host does for it. */
typedef struct
{
    /* Write to DOS's handle 1 or 2; false, and nothing written, when it cannot. */
    bool (*write)(void *context, uint16_t handle, const uint8_t *bytes, uint32_t count,
                  uint32_t *written_out);
    /*
     * The same for a program that set CON to binary (4401h), a TAB a
     * character like any other; NULL where write makes nothing of a TAB.
     */
    bool (*write_binary)(void *context, uint16_t handle, const uint8_t *bytes, uint32_t count,
                         uint32_t *written_out);
    /* Say once that DOS's @p name is not built, as our DLLs' stubs do (ADR-251). */
    void (*stub)(void *context, const char *name);
    /*
     * The rest may be NULL. A vector the system answers before DOS, as the
     * Win16 host answers INT 2Fh: true when it did, with what the run does next.
     */
    bool (*interrupt)(void *context, Vm *vm, uint8_t vector, GuestRegs *regs, cpu_next_t *next_out);
    /*
     * Files, by the system's own words for them (0 is none), with DOS's error
     * code where a call fails; file_open is NULL in a host without files.
     * file_open takes how (dos_open_t) and, for an existing file, INT 21h
     * 3Dh's AL: its access and sharing; a file is made with @p attributes.
     * A write of 0 bytes ends the file at its position.
     */
    uint32_t (*file_open)(void *context, const char *path, uint8_t how, uint8_t mode,
                          uint16_t attributes, uint16_t *error_out);
    bool (*file_read)(void *context, uint32_t file, uint8_t *bytes, uint32_t count,
                      uint32_t *done_out, uint16_t *error_out);
    bool (*file_write)(void *context, uint32_t file, const uint8_t *bytes, uint32_t count,
                       uint32_t *done_out, uint16_t *error_out);
    bool (*file_seek)(void *context, uint32_t file, int32_t distance, uint8_t origin,
                      uint32_t *position_out, uint16_t *error_out);
    void (*file_close)(void *context, uint32_t file);
    /* The file's last write, as DOS's date and time, read or (@p set) written. */
    bool (*file_time)(void *context, uint32_t file, bool set, uint16_t *date, uint16_t *time,
                      uint16_t *error_out);
    /* What was written to the file goes to its disk now, its directory entry too. */
    void (*file_commit)(void *context, uint32_t file);
    bool (*path_delete)(void *context, const char *path, uint16_t *error_out);
    bool (*path_rename)(void *context, const char *from, const char *to, uint16_t *error_out);
    /* DOS's attributes of a path, read or (@p set) written. */
    bool (*path_attributes)(void *context, const char *path, bool set, uint16_t *attributes,
                            uint16_t *error_out);
    /* Directories, drives (0 for A:) and searches, NULL in a host without them. */
    bool (*dir_make)(void *context, const char *path, uint16_t *error_out);
    bool (*dir_remove)(void *context, const char *path, uint16_t *error_out);
    bool (*dir_set)(void *context, const char *path, uint16_t *error_out);
    /* A drive's directory (1 for A:, 0 the current drive), from past its root's backslash. */
    bool (*dir_get)(void *context, uint8_t drive, bool long_names, char *path_out, uint32_t size,
                    uint16_t *error_out);
    uint8_t (*drive_get)(void *context);
    bool (*drive_set)(void *context, uint8_t drive);
    dos_drive_t (*drive_kind)(void *context, uint8_t drive);
    bool (*drive_space)(void *context, uint8_t drive, DosSpace *space_out);
    /* 7303h's: the volume's own geometry where drive_space's is capped; NULL for drive_space's. */
    bool (*exact_space)(void *context, uint8_t drive, DosSpace *space_out);
    /* Drive @p drive's volume (0 for A:). */
    bool (*volume_info)(void *context, uint8_t drive, DosVolume *volume_out, uint16_t *error_out);
    /* A Windows program started: 0 and its exit code (0 for one not waited for), or DOS's error. */
    uint16_t (*start_windows)(void *context, const DosWindowsStart *start, uint32_t *code_out);
    /*
     * A program the current one runs, by its name in capitals (a Windows
     * program's when @p windows); NULL when one such program has ended.
     */
    void (*program_runs)(void *context, const char *name, bool windows);
    /*
     * The program at @p psp is about to end, whoever ends it: what the host
     * keeps for it goes, and the VM is in real mode. One that @p stays
     * resident keeps its memory, and what plays from it.
     */
    void (*program_ends)(void *context, Vm *vm, uint16_t psp, bool stays);
    /* A search's first name and its handle (0 is none), its next names, and its end. */
    bool (*find_first)(void *context, const char *pattern, uint8_t attributes, DosFound *found_out,
                       uint32_t *search_out, uint16_t *error_out);
    bool (*find_next)(void *context, uint32_t search, DosFound *found_out, uint16_t *error_out);
    void (*find_close)(void *context, uint32_t search);
    /* Memory of the host's own, zeroed, kept as long as the host runs; NULL for none. */
    void *(*memory)(void *context, uint32_t bytes);
    void (*local_time)(void *context, DosTime *time_out);
    /* The PC's date and time set, but for the weekday; false for one there is not. */
    bool (*time_set)(void *context, const DosTime *time);
    /* The BIOS's count of ticks, where the host keeps its data area; NULL for the time's own. */
    uint32_t (*tick_count)(void *context);
    /* The PC's name, DOS_MACHINE_NAME bytes: blanks behind it, then a NUL. */
    bool (*machine_name)(void *context, char *name_out);
    /* The byte a device behind @p port answers; false when no device does. */
    bool (*port_in)(void *context, uint16_t port, uint8_t *value_out);
    /* Whether a device behind @p port takes the byte written to it. */
    bool (*port_out)(void *context, uint16_t port, uint8_t value);
} DosOs;

/* DOS's errors, as INT 21h answers them in AX with the carry set. */
#define DOS_ERROR_INVALID_FUNCTION 1U
#define DOS_ERROR_FILE_NOT_FOUND 2U
#define DOS_ERROR_TOO_MANY_FILES 4U
#define DOS_ERROR_ACCESS_DENIED 5U
#define DOS_ERROR_PATH_NOT_FOUND 3U
#define DOS_ERROR_INVALID_HANDLE 6U
#define DOS_ERROR_INVALID_ACCESS 12U
#define DOS_ERROR_INVALID_DATA 13U
#define DOS_ERROR_INVALID_DRIVE 15U
#define DOS_ERROR_NO_MORE_FILES 18U

/* The system file table: AUX, CON and PRN, which the PSP's first handles name, then files. */
#define DOS_FILES 32U
/* A PC's name in 5E00h's form: 15 characters and a NUL. */
#define DOS_MACHINE_NAME 16U
#define DOS_FILE_CON 1U
#define DOS_FILE_FIRST 3U

#define DOS_ACCESS_READ 0U
#define DOS_ACCESS_WRITE 1U
#define DOS_ACCESS_READ_WRITE 2U

typedef enum
{
    /* 3Dh: a file that is there. */
    DosOpenExisting,
    /* 3Ch: made, or emptied when it is there. */
    DosCreate,
    /* 5Bh: made, failing when it is there. */
    DosCreateNew
} dos_open_t;

/* The character devices DOS finds by their names (dos_device_at). */
typedef enum
{
    DosDeviceNone,
    DosDeviceNul,
    DosDeviceCon,
    DosDeviceAux,
    DosDevicePrn,
    DosDeviceClock,
    DosDeviceCom,
    DosDeviceLpt
} dos_device_t;

/*
 * A device's state as its handles share it, the low byte of 4400h's word,
 * which 4401h sets (ADR-349): the standard input and output, NUL, bytes as
 * they are with nothing made of them, input that has not ended, and a
 * device's own bit, always on.
 */
#define DOS_DEVICE_INPUT 0x01U
#define DOS_DEVICE_OUTPUT 0x02U
#define DOS_DEVICE_NUL 0x04U
#define DOS_DEVICE_FAST 0x10U
#define DOS_DEVICE_BINARY 0x20U
#define DOS_DEVICE_MORE 0x40U
#define DOS_DEVICE_ITSELF 0x80U

typedef struct
{
    /* The system's file, 0 for a device. */
    uint32_t file;
    /* The device it is, the console's own or one opened by its name; DosDeviceNone for a file. */
    uint8_t device;
    /* DOS_DEVICE_*'s bits; 0 for a file. */
    uint8_t state;
    /* Its drive, 0 for A:. */
    uint8_t drive;
    /* The handles that name the entry; 0 for a free one. */
    uint16_t references;
    uint8_t access;
    /* Whether a write reached the file since it was opened, which 4400h's bit 6 says. */
    bool written;
    /* Opened with the open mode's bit 7: a child does not get its handles. */
    bool not_inherited;
} DosFile;

/* A DOS program's state, which DOS's callouts keep: a VM's callouts_context. */
typedef struct
{
    const DosOs *os;
    void *os_context;
    uint16_t psp;
    bool ended;
    uint8_t exit_code;
    /* A fault no handler took: the host ends the program with it. */
    bool faulted;
    uint32_t fault_vector;
    /* What has been said not built, a bit each: INT 21h's functions, other vectors, ports. */
    uint32_t said_functions[256 / 32];
    uint32_t said_vectors[256 / 32];
    uint32_t said_ports[65536 / 32];
    /* The segment of the vectors' default handlers: DOS's stubs, or their selector. */
    uint16_t stub_segment;
    /* A protected-mode program's vectors, selector:offset, 0 for the default. */
    uint32_t vectors[256];
    /* Whether the program is one of Windows', which DOS answers through Windows. */
    bool for_windows;
    DosFile files[DOS_FILES];
    /* The disk transfer area, PSP:80h at the start. */
    uint16_t dta_segment;
    uint32_t dta_offset;
    /* The searches: the system's lent, the last one's id, how often any was used, the folders. */
    DosLent lent[DOS_SEARCHES];
    uint16_t searches_lent;
    uint32_t search_uses;
    DosFolders *folders;
    /* The last INT 21h call that failed: its error, which 59h tells. */
    uint16_t last_error;
    /* VERIFY's setting, which 2Eh sets and 54h reads: writes are checked by nothing here. */
    bool verify;
    /* BREAK's, which 33h sets and reads: whether every call looks for Ctrl+C, as none does here. */
    bool break_on;
    /*
     * Whether the box was given the program's standard streams, as a start
     * with redirected handles gives them: their CON is then no console.
     */
    bool streams_given;
} Dos;

/* What serves a DOS program's events: INT 20h and 21h, its own handlers, the stubs. */
extern const CpuCallouts dos_callouts;

/**
 * @brief INT 21h with @p regs, the Dos its callouts context, whatever mode
 * the VM runs: a 16-bit Windows task's DOS3Call and raw INT 21h reach it too.
 */
cpu_next_t dos_int21(Vm *vm, GuestRegs *regs);

/**
 * @brief Keep the error of an INT 21h call that @p regs show failed, for 59h:
 *        a host that answers a call itself, before DOS, says so here
 */
void dos_note_failure(Dos *dos, const GuestRegs *regs);

/**
 * @brief Say once that DOS has not built @p kind, then @p digits hex digits of
 *        @p value: @p said keeps a bit for each @p index
 */
void dos_say(Dos *dos, uint32_t *said, uint32_t index, const char *kind, uint32_t value,
             uint32_t digits);

/**
 * @brief Say once that a program called interrupt @p vector, when the real-mode
 *        handler it comes to, @p segment : @p offset, is that of one nobody serves
 */
void dos_say_unused(Vm *vm, uint8_t vector, uint16_t segment, uint16_t offset);

/**
 * @brief A fault, vectors 0 to 7, that the program has set its own handler
 * for, entered there as its callouts enter a DOS program's, IP at the
 * instruction: true when it was, with what the run does next. A 16-bit
 * Windows task asks it before its fault table (ADR-297).
 */
bool dos_own_fault(Vm *vm, const CpuEvent *event, GuestRegs *regs, cpu_next_t *next_out);

/**
 * @brief Give a protected-mode program vectors of its own (ADR-277), as
 * Windows' DPMI host keeps a task's: INT 21h's 25h and 35h set and read them,
 * a raw INT n enters the program's handler for it, and the defaults are the
 * HLT-IRET stubs at @p stubs, two bytes a vector, where a handler chains.
 */
void dos_protected(Dos *dos, uint16_t stubs);

/**
 * @brief INT 21h's file functions, 3Ch-3Fh, 40h-43h, 45h, 56h, 57h, 5Bh and
 * 5Ch, through the handle table @p dos's PSP names: true when @p regs asked
 * one of them, with what the run does next.
 */
bool dos_files_call(Vm *vm, Dos *dos, GuestRegs *regs, cpu_next_t *next_out);

/**
 * @brief INT 21h's directories, drives, searches and clock: 0Eh, 19h, 1Ah,
 * 2Ah, 2Ch, 2Fh, 36h, 39h-3Bh, 4408h, 4409h, 47h, 4Eh, 4Fh, 5Ah and 7147h.
 */
bool dos_dirs_call(Vm *vm, Dos *dos, GuestRegs *regs, cpu_next_t *next_out);

/* Whether DOS has drive @p drive, 0 for A:: one whose free space can be read. */
bool dos_drive_exists(Dos *dos, uint8_t drive);

/**
 * @brief The two file control blocks of the PSP at @p psp from its tail, as
 * Windows 95 fills a program's that it starts itself
 *
 * @return AX for the program's entry: AL FFh where the first's drive does
 *         not exist, AH the same for the second's
 */
uint16_t dos_tail_fcbs(Vm *vm, Dos *dos, uint16_t psp);

/**
 * @brief A file opened or made at @p path as 3Ch, 3Dh or 5Bh (@p how) would,
 * for the host's own calls over DOS's (KERNEL's OpenFile and _lopen): its
 * handle in @p handle_out, or DOS's error.
 */
bool dos_open_path(Vm *vm, Dos *dos, const char *path, uint8_t how, uint8_t mode,
                   uint16_t attributes, uint16_t *handle_out, uint16_t *error_out);

/**
 * @brief 6C00h over @p path, and 716Ch: opened, emptied or made as DX's
 *        actions say, BL its access and sharing, CX the attributes it is made
 *        with; CX says which it was
 */
cpu_next_t dos_open_extended(Vm *vm, Dos *dos, GuestRegs *regs, const char *path);

/** @brief 3Eh for the host's own calls: false for a handle that names nothing. */
bool dos_close_handle(Vm *vm, Dos *dos, uint16_t handle);

/** @brief Whether DOS @p handle names CON, the console device */
bool dos_handle_is_con(Vm *vm, const Dos *dos, uint16_t handle);

/** @brief The state of the device @p handle names, DOS_DEVICE_*'s bits; NULL for a file or none */
uint8_t *dos_device_state(Vm *vm, Dos *dos, uint16_t handle);

/*
 * The device @p path names as DOS finds one: its last part, an extension or
 * a colon after it left out, is NUL, CON, AUX, PRN, CLOCK$, COM1 to COM4 or
 * LPT1 to LPT3. @p directory_out says whether the directory before it is
 * there; without one, the device is not found.
 */
dos_device_t dos_device_at(Dos *dos, const char *path, bool *directory_out);

/*
 * @p count bytes to the current program's handle @p handle, wherever its
 * table sends them: CON's to the console (handle 2's to its error stream),
 * a file's into the file, another device's taken and dropped. None writes
 * nothing; only 40h ends a file with them. False for a handle that names
 * nothing, or a file that refuses them, @p error_out then DOS's error.
 */
bool dos_handle_write(Vm *vm, Dos *dos, uint16_t handle, const uint8_t *bytes, uint32_t count,
                      uint32_t *written_out, uint16_t *error_out);

/* The host's file behind the current program's handle @p handle, for a Windows program it starts.
 */
uint32_t dos_handle_host(Vm *vm, const Dos *dos, uint16_t handle);

/*
 * Up to @p count bytes from the current program's handle @p handle: a
 * file's from its position, none from a device (the console's keys are the
 * character layer's). False for a handle that names nothing or a file that
 * refuses reads, @p error_out then DOS's error.
 */
bool dos_handle_read(Vm *vm, Dos *dos, uint16_t handle, uint8_t *bytes, uint32_t count,
                     uint32_t *read_out, uint16_t *error_out);

/* A file handle's position @p count bytes back, after a read that only looked. */
void dos_handle_unread(Vm *vm, Dos *dos, uint16_t handle, uint32_t count);

/** @brief The last write's date and time of the file @p handle names, as 57h reads them. */
bool dos_handle_time(Vm *vm, Dos *dos, uint16_t handle, uint16_t *date_out, uint16_t *time_out);

/** @brief The file table at a program's start: the three devices, no file. */
void dos_files_start(Dos *dos);

/**
 * @brief The handles a child gets: each of those in the table of the
 *        program at @p parent, but a file's opened not to be handed down,
 *        each entry named once more
 */
void dos_files_inherit(Vm *vm, Dos *dos, uint16_t parent, uint8_t handles_out[DOS_HANDLES]);

/** @brief Close every handle of the program at @p psp, as DOS does at its end */
void dos_files_close_all(Vm *vm, Dos *dos, uint16_t psp);

/**
 * @brief Make @p vm a DOS program's, whose PSP is at @p psp, served by @p os
 */
void dos_start(Vm *vm, Dos *dos, const DosOs *os, void *os_context, uint16_t psp);

/**
 * @brief What the program in @p image needs past its PSP
 *
 * DosLoadTooBig for a .COM past FF00h bytes, DosLoadBadHeader for an MZ
 * header that does not describe its file.
 */
dos_load_error_t dos_image_needs(const DosImage *image, bool mz, DosNeeds *needs_out);

/**
 * @brief The paragraph after the memory a program at @p psp gets below @p limit
 *
 * A .COM gets all of it; an MZ its module, and as much of what it asks past
 * it as there is, at least its minimum. 0 when the program does not fit.
 */
uint16_t dos_image_top(const DosNeeds *needs, bool mz, uint16_t psp, uint16_t limit);

/**
 * @brief Copy the program in @p image past its PSP at @p psp, relocated, and
 *        give it DOS's first registers for its kind
 *
 * AX and BX are left 0: they say whether the file control blocks name drives
 * that are there, which the caller knows.
 */
dos_load_error_t dos_image_load(Vm *vm, const DosImage *image, bool mz, uint16_t psp, uint16_t top,
                                GuestRegs *regs);

/**
 * @brief Copy the program in @p image to @p segment as an overlay: no PSP, a
 *        .COM's whole file and an MZ's module, its relocations by @p factor
 */
dos_load_error_t dos_image_overlay(Vm *vm, const DosImage *image, bool mz, uint16_t segment,
                                   uint16_t factor);

/** @brief Lay out a PSP at @p psp as Windows 95's DOS box laid one out (Q101DOSV) */
bool dos_psp_lay(Vm *vm, uint16_t psp, const DosPsp *fields);

/** @brief A file control block that names nothing: the default drive, then blanks */
void dos_psp_blank_fcb(uint8_t *fcb);

/** @brief Name the arena header at @p header after the file @p path names, as DOS 4 and later do */
bool dos_arena_name(Vm *vm, uint16_t header, const char *path);

/**
 * @brief Lay out the low megabyte and load @p program into it
 *
 * The vector table points at the host's stubs, the environment and the
 * PSP follow Windows 95's DOS box, and the program gets DOS's first
 * registers for its kind.
 */
dos_load_error_t dos_load(Vm *vm, const DosProgram *program, DosLoaded *loaded_out);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_DOS_H_ */
