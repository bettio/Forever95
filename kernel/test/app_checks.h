/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _APP_CHECKS_H_
#define _APP_CHECKS_H_

/*
 * How a test program tells the kernel what it found. Some milestones ask for a
 * PE that calls every API and validates the results internally, and a program
 * cannot reach the test controller: it has one channel out that the kernel
 * cannot write for it, which is the status it terminates with.
 *
 * The program sets one bit per check it performed and passed and exits with the
 * signature above them. A program that faulted, was trapped or never finished
 * produces no signature, so every check it was supposed to make reads as a
 * failure rather than as a zero that might mean anything.
 *
 * Deliberately macros and nothing else. This file is compiled by the cross
 * compiler as part of the kernel and by clang as part of a Windows program, and
 * a declaration that suited one would break the other.
 */
#define APP_CHECKS_SIGNATURE 0xF95A

#define APP_CHECKS_STATUS(bits) ((APP_CHECKS_SIGNATURE << 16) | ((bits) & 0xFFFF))

#define APP_CHECKS_HAS_SIGNATURE(status) (((status) >> 16) == APP_CHECKS_SIGNATURE)

#define APP_CHECKS_BITS(status) ((status) & 0xFFFF)

/* k32.metadata, one bit per check the M9 program makes. */
#define APP_META_COMMAND_LINE 0x0001
#define APP_META_MODULE_NAME 0x0002
#define APP_META_ENVIRONMENT 0x0004
#define APP_META_STARTUP_INFO 0x0008
#define APP_META_GETVERSION 0x0010
#define APP_META_LAST_ERROR 0x0020
#define APP_META_MODULE_TRUNCATED 0x0040
#define APP_META_MODULE_INVALID 0x0080
#define APP_META_STACK_BALANCE 0x0100

/* k32.nls, one bit per check the M10 program makes. */
#define APP_NLS_ACP 0x0001
#define APP_NLS_OEMCP 0x0002
#define APP_NLS_CPINFO_ACP 0x0004
#define APP_NLS_CPINFO_OEM 0x0008
#define APP_NLS_CPINFO_NORMALIZED 0x0010
#define APP_NLS_CPINFO_UNSUPPORTED 0x0020
#define APP_NLS_CPINFO_NULL 0x0040
#define APP_NLS_LAST_ERROR 0x0080
#define APP_NLS_STACK_BALANCE 0x0100

/* k32.virtualalloc, one bit per check the M11 program makes. */
#define APP_MEM_RESERVE 0x0001
#define APP_MEM_COMMIT 0x0002
#define APP_MEM_ZERO_FILL 0x0004
#define APP_MEM_RELEASE 0x0008
#define APP_MEM_REALLOC_AFTER_RELEASE 0x0010
#define APP_MEM_DECOMMIT 0x0020
#define APP_MEM_RECOMMIT_KEEPS_DATA 0x0040
#define APP_MEM_ZERO_SIZE 0x0080
#define APP_MEM_BAD_PROTECTION 0x0100
#define APP_MEM_RELEASE_NONZERO_SIZE 0x0200
#define APP_MEM_RELEASE_NOT_BASE 0x0400
#define APP_MEM_COMMIT_INCOMPATIBLE 0x0800
#define APP_MEM_OUT_OF_MEMORY 0x1000
#define APP_MEM_STACK_BALANCE 0x2000
#define APP_MEM_NOACCESS_RESERVE 0x4000
#define APP_MEM_MANY 0x8000

/* k32.seh, one bit per check the M12 program makes. */
#define APP_SEH_FS_INITIAL 0x0001
#define APP_SEH_PUSH 0x0002
#define APP_SEH_RESTORE 0x0004
#define APP_SEH_STACK_BOUNDS 0x0008
#define APP_SEH_LAST_ERROR_SLOT 0x0010
#define APP_SEH_UNHANDLED_FILTER 0x0020
#define APP_SEH_STACK_BALANCE 0x0040

/* k32.seh_dispatch, one bit per check the dispatch program makes (ADR-247). */
#define APP_SEHD_RECORD 0x0001
#define APP_SEHD_CONTEXT 0x0002
#define APP_SEHD_RETURN 0x0004
#define APP_SEHD_RESUME 0x0008
#define APP_SEHD_SEARCH_ORDER 0x0010
#define APP_SEHD_NESTED 0x0020
#define APP_SEHD_ARGUMENTS 0x0040
#define APP_SEHD_CHAIN_KEPT 0x0080
#define APP_SEHD_STACK_BALANCE 0x0100

/* k32.seh_continue (app_seh_continue.c): a CONTEXT gone on from through the kernel (ADR-264). */
#define APP_SEHC_MOVED 0x0001
#define APP_SEHC_SEGMENTS 0x0002
#define APP_SEHC_FLAGS 0x0004

/* k32.seh_top (app_seh_top.c): the base frame and UnhandledExceptionFilter (ADR-263). */
#define APP_SEHT_BASE_FRAME 0x0001
#define APP_SEHT_FILTER_CONTINUES 0x0002
#define APP_SEHT_FILTER_EXECUTES 0x0004
#define APP_SEHT_FILTER_PASSES 0x0008
#define APP_SEHT_THREAD_BASE_FRAME 0x0010
#define APP_SEHT_TOP_WORDS 0x0020
#define APP_SEHT_THREAD_TOP_WORDS 0x0040

/* process.fault_seh (app_fault_seh.c): faults offered to the program's frames (ADR-265). */
#define APP_FSEH_WRITE 0x0001
#define APP_FSEH_READ 0x0002
#define APP_FSEH_DIVIDE 0x0004
#define APP_FSEH_INVALID 0x0008
#define APP_FSEH_CONTEXT 0x0010
#define APP_FSEH_BREAKPOINT 0x0020

/* process.ldt (ADR-267, ADR-333): a process's own descriptor table. */
#define APP_LDT_FAR_CALL 0x0001
#define APP_LDT_RIGHTS 0x0002
#define APP_LDT_REFUSED 0x0004
#define APP_LDT_ALL_OR_NONE 0x0008
#define APP_LDT_KEPT 0x0010
#define APP_LDT_NULLED 0x0020
#define APP_LDT_PREEMPTED 0x0040
#define APP_LDT_GROWN 0x0080
#define APP_LDT_CHILD 0x0100
#define APP_LDT_TAKEN 0x0200

/* process.ldt_fault (ADR-268, ADR-333): faults from 16-bit code, on the flat stack the thread
 * names. */
#define APP_LDTF_INT21 0x0001
#define APP_LDTF_PRIVILEGED 0x0002
#define APP_LDTF_BREAKPOINT 0x0004
#define APP_LDTF_WENT_ON 0x0008
#define APP_LDTF_STALE_CS 0x0010
#define APP_LDTF_FIELD 0x0020
#define APP_LDTF_GATE 0x0040
#define APP_LDTF_KERNEL 0x0080
#define APP_LDTF_ABSENT 0x0100

/* gui.vm_pm16 (ADR-276): the VM host's native backend, from 16-bit code on the LDT. */
#define APP_PM16_PASCAL 0x0001
#define APP_PM16_REGISTER 0x0002
#define APP_PM16_CDECL 0x0004
#define APP_PM16_NESTED 0x0008
#define APP_PM16_CATCH 0x0010
#define APP_PM16_NULLED 0x0020
#define APP_PM16_STOPPED 0x0040
#define APP_PM16_RESTORED 0x0080
#define APP_PM16_INTERRUPTS 0x0100
#define APP_PM16_FLAG 0x0200
#define APP_PM16_PORTS 0x0400
#define APP_PM16_HALT 0x0800
#define APP_PM16_DEEP 0x1000
#define APP_PM16_DIVIDE 0x2000
#define APP_PM16_EXHAUSTED 0x4000

/* k32.foreign_library (ADR-269): LoadLibraryA of 16-bit and DOS modules. */
#define APP_FLIB_NE_LIBRARY 0x0001
#define APP_FLIB_NE_LIBRARY_DATA 0x0002
#define APP_FLIB_NE_PROGRAM 0x0004
#define APP_FLIB_DOS_PROGRAM 0x0008
#define APP_FLIB_CATALOG 0x0010

/* k32.foreign_drive and k32.foreign_no_host (ADR-269): DOS programs from C: in the DOS host. */
#define APP_FDRV_COM 0x0001
#define APP_FDRV_MZ 0x0002
#define APP_FDRV_LE 0x0004
#define APP_FDRV_SEEN 0x0008
#define APP_FDRV_NO_HOST 0x0010
#define APP_FDRV_CATALOG 0x0020
#define APP_FDRV_NE 0x0040
#define APP_FDRV_SHELL_COM 0x0080
#define APP_FDRV_NE_TAIL 0x0100

/* vm86.low_memory (ADR-271): a process's own low megabyte. */
#define APP_V86L_GIVEN 0x0001
#define APP_V86L_ZEROED 0x0002
#define APP_V86L_WRITABLE 0x0004
#define APP_V86L_BOUNDED 0x0008
#define APP_V86L_AGAIN 0x0010
#define APP_V86L_CHILD 0x0020

/* vm86.run (ADR-270): real-mode code in virtual-8086 mode. */
#define APP_V86R_NOT_RUN 0x0001
#define APP_V86R_REGISTERS 0x0002
#define APP_V86R_INTERRUPT 0x0004
#define APP_V86R_PORT 0x0008
#define APP_V86R_HALT 0x0010
#define APP_V86R_FAULT 0x0020
#define APP_V86R_PREEMPTED 0x0040
#define APP_V86R_BREAKPOINT 0x0080

/* vm86.flags (ADR-270): the guest's interrupt flag, kept virtual. */
#define APP_V86F_PUSHF 0x0001
#define APP_V86F_POPF 0x0002
#define APP_V86F_PUSHFD 0x0004
#define APP_V86F_IRET 0x0008
#define APP_V86F_KEPT 0x0010
#define APP_V86F_CLI_SPIN 0x0020
#define APP_V86F_GIVEN 0x0040
#define APP_V86F_STEP 0x0080

/* vm86.stopped (ADR-303): a run with a deadline, and the interrupt window. */
#define APP_V86S_DEADLINE 0x0001
#define APP_V86S_PAST 0x0002
#define APP_V86S_STI 0x0004
#define APP_V86S_POPF 0x0008
#define APP_V86S_IRET 0x0010
#define APP_V86S_STI_CLI 0x0020
#define APP_V86S_ON 0x0040
#define APP_V86S_HIDDEN 0x0080
#define APP_V86S_NESTED 0x0100
#define APP_V86S_UNTIMED 0x0200

/* vm86.protected (ADR-334): protected-mode code run through the process's own table. */
#define APP_PRUN_REGISTERS 0x0001
#define APP_PRUN_INTERRUPTS 0x0002
#define APP_PRUN_PRIVILEGED 0x0004
#define APP_PRUN_GATE 0x0008
#define APP_PRUN_PAGE 0x0010
#define APP_PRUN_ABSENT 0x0020
#define APP_PRUN_REFUSED 0x0040
#define APP_PRUN_NULLED 0x0080
#define APP_PRUN_DEADLINE 0x0100
#define APP_PRUN_PAST 0x0200
#define APP_PRUN_STEP 0x0400
#define APP_PRUN_POPF 0x0800
#define APP_PRUN_FLAT 0x1000
#define APP_PRUN_THREADS 0x2000
#define APP_PRUN_NOT_RUN 0x4000

/* vm86.video (ADR-358): a mapping's pages as a DOS program's video memory. */
#define APP_V86V_NONE 0x0001
#define APP_V86V_SHOWN 0x0002
#define APP_V86V_MOVED 0x0004
#define APP_V86V_END 0x0008
#define APP_V86V_CLOSED 0x0010
#define APP_V86V_OWN 0x0020
#define APP_V86V_HELD 0x0040
#define APP_V86V_REFUSED 0x0080

/* k32.seh_unwind, one bit per check the unwind program makes (ADR-247). */
#define APP_SEHU_ORDER 0x0001
#define APP_SEHU_RECORD 0x0002
#define APP_SEHU_RETURN 0x0004
#define APP_SEHU_EXIT 0x0008
#define APP_SEHU_NONCONTINUABLE 0x0010
#define APP_SEHU_DISPOSITION 0x0020
#define APP_SEHU_COLLIDED 0x0040
#define APP_SEHU_TARGET 0x0080
#define APP_SEHU_CHAIN_KEPT 0x0100
#define APP_SEHU_STACK_BALANCE 0x0200

/* dll.winspool, one bit per check the program of our WINSPOOL.DRV makes (ADR-251). */
#define APP_WINSPOOL_OPEN 0x0001
#define APP_WINSPOOL_CLOSE_PROPERTIES 0x0002
#define APP_WINSPOOL_STACK_BALANCE 0x0004
#define APP_WINSPOOL_ENUM 0x0008

/* dll.winspool_stubs: the printer-installing calls ours does not build (acrobat-setup). */
#define APP_WINSPOOL_STUBS_FAILED 0x0001
#define APP_WINSPOOL_STUBS_UNWRITTEN 0x0002
#define APP_WINSPOOL_STUBS_STACK_BALANCE 0x0004

/* dll.not_installed: our DLLs for what is not installed (ADR-855). */
#define APP_NOT_INSTALLED_STACK_BALANCE 0x0001
#define APP_NOT_INSTALLED_INPUT_METHOD 0x0002
#define APP_NOT_INSTALLED_VIDEO 0x0004
#define APP_NOT_INSTALLED_NETWORK_PLAY 0x0008
#define APP_NOT_INSTALLED_DIRECT_INPUT 0x0010

/* dll.version_info and dll.version_w95: our VERSION.DLL reading files on C: (acrobat-setup). */
#define APP_VERSION_SIZE 0x0001
#define APP_VERSION_BLOCK 0x0002
#define APP_VERSION_QUERY 0x0004
#define APP_VERSION_CUT 0x0008
#define APP_VERSION_ERRORS 0x0010
#define APP_VERSION_WIDE 0x0020
#define APP_VERSION_STACK_BALANCE 0x0040
#define APP_VERSION_W95_SIZES 0x0001
#define APP_VERSION_W95_HEADS 0x0002
#define APP_VERSION_W95_PLACES 0x0004

/* dll.version_find: VerFindFileA, VerLanguageNameA and VerInstallFileA's stub (acrobat-setup). */
#define APP_VERSION_FIND_PLACES 0x0001
#define APP_VERSION_FIND_SMALL 0x0002
#define APP_VERSION_FIND_IN_USE 0x0004
#define APP_VERSION_FIND_NAMES 0x0008
#define APP_VERSION_FIND_INSTALL 0x0010

/* ole.init, one bit per check the program of our OLE32.DLL's start makes (ADR-251). */
#define APP_OLE_INIT_COUNTS 0x0001
#define APP_OLE_INIT_THREAD 0x0002
#define APP_OLE_INIT_MALLOC 0x0004
#define APP_OLE_INIT_TASK_MEMORY 0x0008
#define APP_OLE_INIT_STUB 0x0010
#define APP_OLE_INIT_STACK_BALANCE 0x0020
#define APP_OLE_INIT_COM 0x0040

/* ole.shell_link: the shell's link class in our OLE32.DLL (ADR-289). */
#define APP_SHELL_LINK_MADE 0x0001
#define APP_SHELL_LINK_BYTES 0x0002
#define APP_SHELL_LINK_LOADED 0x0004
#define APP_SHELL_LINK_RESOLVE 0x0008
#define APP_SHELL_LINK_REFUSED 0x0010
#define APP_SHELL_LINK_SERVER 0x0020
#define APP_SHELL_LINK_DESCRIPTION 0x0040
#define APP_SHELL_LINK_DOT 0x0080
#define APP_SHELL_LINK_NO_WORKING 0x0100

/* ole.guids: OLE32's GUIDs as text and what the registry says of a class (ADR-251). */
#define APP_OLE_GUIDS_WRITTEN 0x0001
#define APP_OLE_GUIDS_READ 0x0002
#define APP_OLE_GUIDS_REFUSED 0x0004
#define APP_OLE_GUIDS_PROG_ID 0x0008
#define APP_OLE_GUIDS_USER_TYPE 0x0010
#define APP_OLE_GUIDS_MISC_STATUS 0x0020
#define APP_OLE_GUIDS_TREAT_AS 0x0040
#define APP_OLE_GUIDS_MADE 0x0080

/* ole.wordpad, one bit per check the program of RICHED32's and OLEDLG's OLE32 calls makes. */
#define APP_OLE_WORDPAD_OLE1 0x0001
#define APP_OLE_WORDPAD_INTERFACE 0x0002
#define APP_OLE_WORDPAD_STUB 0x0004
#define APP_OLE_WORDPAD_CREATE 0x0008
#define APP_OLE_WORDPAD_LINK 0x0010

/* ole.classes: OLE32's class objects, locks, message filter and accelerators (ADR-251). */
#define APP_OLE_CLASSES_REGISTERED 0x0001
#define APP_OLE_CLASSES_FOUND 0x0002
#define APP_OLE_CLASSES_CREATED 0x0004
#define APP_OLE_CLASSES_SINGLE_USE 0x0008
#define APP_OLE_CLASSES_REVOKED 0x0010
#define APP_OLE_CLASSES_LOCKS 0x0020
#define APP_OLE_CLASSES_FILTER 0x0040
#define APP_OLE_CLASSES_LIBRARY 0x0080
#define APP_OLE_CLASSES_ACCELERATOR 0x0100

/* ole.memory: OLE32's streams and lock bytes over Global memory (ADR-251). */
#define APP_OLE_MEMORY_WRITTEN 0x0001
#define APP_OLE_MEMORY_READ 0x0002
#define APP_OLE_MEMORY_RESIZED 0x0004
#define APP_OLE_MEMORY_CLONED 0x0008
#define APP_OLE_MEMORY_OWN_BLOCK 0x0010
#define APP_OLE_MEMORY_COPIED 0x0020
#define APP_OLE_MEMORY_LEFT 0x0040
#define APP_OLE_MEMORY_LOCK_BYTES 0x0080

/* ole.data: OleDuplicateData and ReleaseStgMedium (ADR-251). */
#define APP_OLE_DATA_BLOCK 0x0001
#define APP_OLE_DATA_BITMAP 0x0002
#define APP_OLE_DATA_PALETTE 0x0004
#define APP_OLE_DATA_PICTURE 0x0008
#define APP_OLE_DATA_RELEASED 0x0010
#define APP_OLE_DATA_HELD 0x0020

/* ole.storage: OLE32's storages in memory and what OLE keeps in them (ADR-251). */
#define APP_OLE_STORAGE_MADE 0x0001
#define APP_OLE_STORAGE_NAMES 0x0002
#define APP_OLE_STORAGE_ENUMERATED 0x0004
#define APP_OLE_STORAGE_RENAMED 0x0008
#define APP_OLE_STORAGE_CLASS 0x0010
#define APP_OLE_STORAGE_USER_TYPE 0x0020
#define APP_OLE_STORAGE_CONVERT 0x0040
#define APP_OLE_STORAGE_COPIED 0x0080
#define APP_OLE_STORAGE_MOVED 0x0100
#define APP_OLE_STORAGE_REOPENED 0x0200
#define APP_OLE_STORAGE_TEMPORARY 0x0400
#define APP_OLE_STORAGE_TEMPORARY_REFUSED 0x0800

/* ole.clipboard (ADR-251): the first program sets OLE's clipboard, the second reads it. */
#define APP_OLE_CLIPF_SET 0x0001
#define APP_OLE_CLIPF_RENDERED 0x0002
#define APP_OLE_CLIPF_READ_BACK 0x0004
#define APP_OLE_CLIPF_EMPTIED_ELSEWHERE 0x0008
#define APP_OLE_CLIPF_FLUSHED 0x0010
#define APP_OLE_CLIPF_UNINITIALIZED 0x0020

#define APP_OLE_CLIPS_READ 0x0001

/* ole.objects: what OLE32 lends a server, monikers to running state (ADR-251). */
#define APP_OLE_OBJECTS_MONIKERS 0x0001
#define APP_OLE_OBJECTS_RUNNING_TABLE 0x0002
#define APP_OLE_OBJECTS_BIND_CONTEXT 0x0004
#define APP_OLE_OBJECTS_OLE_HOLDER 0x0008
#define APP_OLE_OBJECTS_DATA_HOLDER 0x0010
#define APP_OLE_OBJECTS_DROP_TARGET 0x0020
#define APP_OLE_OBJECTS_RUNNING_STATE 0x0040

/* ole.drag, one bit per drag the program of DoDragDrop within one process makes (ADR-258). */
#define APP_OLE_DRAG_DROPPED 0x0001
#define APP_OLE_DRAG_CANCELLED 0x0002
#define APP_OLE_DRAG_NOWHERE 0x0004
#define APP_OLE_DRAG_OTHER 0x0008

/* ole.automation: our OLEAUT32.DLL's BSTRs, VARIANTs and error objects (ADR-251). */
#define APP_OLE_AUTO_BSTR 0x0001
#define APP_OLE_AUTO_VARIANT 0x0002
#define APP_OLE_AUTO_BY_REFERENCE 0x0004
#define APP_OLE_AUTO_ERROR_INFO 0x0008
#define APP_OLE_AUTO_STUB 0x0010
#define APP_OLE_AUTO_ORDINALS 0x0020

/* ole.dialogs: our OLEDLG.DLL's ordinals and its boxes, none built (ADR-251). */
#define APP_OLE_DIALOGS_ORDINALS 0x0001
#define APP_OLE_DIALOGS_CANCELLED 0x0002

/*
 * gui.mspaint_tools, gui.mspaint_files, gui.mspaint_edit and the roles after
 * them: Paint used, its pictures read back (ADR-251). Each role's own bits
 * lie between the first two and the last, which they share.
 */
#define APP_MSPAINT_USE_STARTED 0x0001
#define APP_MSPAINT_USE_CLOSED 0x0002
#define APP_MSPAINT_USE_WAITED 0x1000
#define APP_MSPAINT_TOOLS_SAVED 0x0004
#define APP_MSPAINT_TOOLS_PENCIL 0x0008
#define APP_MSPAINT_TOOLS_LINE 0x0010
#define APP_MSPAINT_TOOLS_RECTANGLE 0x0020
#define APP_MSPAINT_TOOLS_ELLIPSE 0x0040
#define APP_MSPAINT_TOOLS_FILL 0x0080
#define APP_MSPAINT_TOOLS_FILL_AROUND 0x0100
#define APP_MSPAINT_FILES_SAVED 0x0004
#define APP_MSPAINT_FILES_NEW 0x0008
#define APP_MSPAINT_FILES_OPENED 0x0010
#define APP_MSPAINT_FILES_RESAVED 0x0020
#define APP_MSPAINT_EDIT_COPIED 0x0004
#define APP_MSPAINT_EDIT_PASTED 0x0008
#define APP_MSPAINT_EDIT_UNDONE 0x0010
#define APP_MSPAINT_EDIT_INVERTED 0x0020
#define APP_MSPAINT_EDIT_FLIPPED 0x0040
#define APP_MSPAINT_EDIT_STRETCHED 0x0080
#define APP_MSPAINT_EDIT_ATTRIBUTES 0x0100
#define APP_MSPAINT_EDIT_COLORS 0x0200
#define APP_MSPAINT_EDIT_ZOOMED 0x0400
#define APP_MSPAINT_EDIT_UNDONE_SAVED 0x0800
#define APP_MSPAINT_FORMATS_24 0x0004
#define APP_MSPAINT_FORMATS_256 0x0008
#define APP_MSPAINT_FORMATS_16 0x0010
#define APP_MSPAINT_FORMATS_MONO 0x0020
#define APP_MSPAINT_FORMATS_KEPT 0x0040
#define APP_MSPAINT_FORMATS_OPENED 0x0080
#define APP_MSPAINT_FORMATS_PALETTE 0x0100
#define APP_MSPAINT_VIEW_COLORS 0x0004
#define APP_MSPAINT_VIEW_BARS 0x0008
#define APP_MSPAINT_VIEW_THUMBNAIL 0x0010
#define APP_MSPAINT_VIEW_BITMAP 0x0020
#define APP_MSPAINT_VIEW_ZOOM 0x0040
#define APP_MSPAINT_SPRAY_AIRBRUSH 0x0004
#define APP_MSPAINT_SPRAY_ERASED 0x0008
#define APP_MSPAINT_SPRAY_COLOR_ERASED 0x0010
#define APP_MSPAINT_SPRAY_PICKED 0x0020
#define APP_MSPAINT_TEXT_FONTS 0x0004
#define APP_MSPAINT_TEXT_OPAQUE 0x0008
#define APP_MSPAINT_TEXT_TRANSPARENT 0x0010
#define APP_MSPAINT_SHAPES_CURVE 0x0004
#define APP_MSPAINT_SHAPES_POLYGON 0x0008
#define APP_MSPAINT_SHAPES_ROUNDED 0x0010
#define APP_MSPAINT_SHAPES_BRUSH 0x0020
#define APP_MSPAINT_SHAPES_WIDE 0x0040
#define APP_MSPAINT_SHAPES_RIGHT 0x0080
#define APP_MSPAINT_SHAPES_FILLED 0x0100
#define APP_MSPAINT_SELECT_MOVED 0x0004
#define APP_MSPAINT_SELECT_COPIED 0x0008
#define APP_MSPAINT_SELECT_CLEARED 0x0010
#define APP_MSPAINT_SELECT_CUT 0x0020
#define APP_MSPAINT_SELECT_COPY_TO 0x0040
#define APP_MSPAINT_SELECT_PASTED 0x0080
#define APP_MSPAINT_IMAGE_ROTATED 0x0004
#define APP_MSPAINT_IMAGE_SKEWED 0x0008
#define APP_MSPAINT_IMAGE_INVERTED 0x0010
#define APP_MSPAINT_IMAGE_UNDONE 0x0020
#define APP_MSPAINT_IMAGE_CLEARED 0x0040
#define APP_MSPAINT_IMAGE_BLACK_WHITE 0x0080
#define APP_MSPAINT_BOXES_PRINT 0x0004
#define APP_MSPAINT_BOXES_PAGE_SETUP 0x0008
#define APP_MSPAINT_BOXES_PREVIEW 0x0010
#define APP_MSPAINT_BOXES_HELP 0x0020
#define APP_MSPAINT_BOXES_ABOUT 0x0040
#define APP_MSPAINT_BOXES_WALLPAPER 0x0080
#define APP_MSPAINT_WALLPAPER_TILED 0x0004
#define APP_MSPAINT_WALLPAPER_KEPT 0x0008
#define APP_MSPAINT_WALLPAPER_CENTRED 0x0010

/* The big role: a 1024x768 picture copied whole. */
#define APP_MSPAINT_BIG_COPIED 0x0004

/* gui.destroy_family: a child destroyed from its parent's WM_DESTROY. */
#define APP_GUI_FAMILY_INSIDE 0x0001
#define APP_GUI_FAMILY_ORDER 0x0002
#define APP_GUI_FAMILY_GONE 0x0004

/* gui.placement: SetWindowPlacement with a normal rectangle off the work area. */
#define APP_GUI_PLACEMENT_DEFAULT 0x0001
#define APP_GUI_PLACEMENT_FAR 0x0002
#define APP_GUI_PLACEMENT_KEPT 0x0004
#define APP_GUI_PLACEMENT_MADE_MINIMIZED 0x0008
#define APP_GUI_PLACEMENT_ICON_OPENS 0x0010

/* gui.dib_rle: compressed DIBs, as Paint's tool strip is one. */
#define APP_GUI_RLE_SET_DIBITS 0x0001
#define APP_GUI_RLE_STRETCH 0x0002
#define APP_GUI_RLE_NO_SECTION 0x0004

/* gui.end_dialog_owner: a modal dialog's disabled owner active again at its end. */
#define APP_GUI_END_OWNER_RAN 0x0001
#define APP_GUI_END_OWNER_ACTIVE 0x0002
#define APP_GUI_END_OWNER_BOX 0x0004

/* gui.wordpad_*: Windows 95's WordPad from C:, over RICHED32 and Windows 95's OLEDLG (ADR-256). */
#define APP_WORDPAD_STARTED 0x0001
#define APP_WORDPAD_UNTITLED 0x0002
#define APP_WORDPAD_EDITOR 0x0004
#define APP_WORDPAD_CLOSED 0x0008
#define APP_WORDPAD_FILES_SAVED 0x0010
#define APP_WORDPAD_FILES_NEW 0x0020
#define APP_WORDPAD_FILES_OPENED 0x0040
#define APP_WORDPAD_FILES_TEXT 0x0080
#define APP_WORDPAD_FILES_README 0x0100
#define APP_WORDPAD_INSERT_LISTED 0x0010
#define APP_WORDPAD_INSERT_INSERTED 0x0020
#define APP_WORDPAD_FORMAT_STYLES 0x0010
#define APP_WORDPAD_FORMAT_INDENT 0x0020
#define APP_WORDPAD_FORMAT_TAB 0x0040
#define APP_WORDPAD_FORMAT_BULLET 0x0080
#define APP_WORDPAD_EDIT_COPIED 0x0010
#define APP_WORDPAD_EDIT_PASTED 0x0020
#define APP_WORDPAD_EDIT_FOUND 0x0040
#define APP_WORDPAD_EDIT_REPLACED 0x0080
#define APP_WORDPAD_EDIT_CUT 0x0100
#define APP_WORDPAD_DRAG_SELECTED 0x0010
#define APP_WORDPAD_DRAG_MOVED 0x0020
#define APP_WORDPAD_PASTE_LISTED 0x0010
#define APP_WORDPAD_PASTE_CANCELLED 0x0020
#define APP_WORDPAD_BOXES_PAGE_SETUP 0x0010
#define APP_WORDPAD_BOXES_PRINT 0x0020
#define APP_WORDPAD_BOXES_OPTIONS 0x0040
#define APP_WORDPAD_BOXES_INSERT_OBJECT 0x0080
#define APP_WORDPAD_BOXES_ABOUT_HELP 0x0100
#define APP_WORDPAD_BOXES_EXIT 0x0200
#define APP_WORDPAD_FONTS_LISTED 0x0010
#define APP_WORDPAD_FONTS_SAVED 0x0020

/* gui.mspaint_start: Windows 95's Paint from C:, over our OLE DLLs (ADR-251). */
#define APP_MSPAINT_STARTED 0x0001
#define APP_MSPAINT_UNTITLED 0x0002
#define APP_MSPAINT_CLOSED 0x0004

/* pe.reloc, one bit per check the M17 program makes. */
#define APP_RELOC_CODE 0x0001
#define APP_RELOC_DATA 0x0002
#define APP_RELOC_IMAGE_BASE 0x0004
#define APP_RELOC_HEADER 0x0008
#define APP_RELOC_MODULE_HANDLE 0x0010
#define APP_RELOC_STACK_BALANCE 0x0020

/* pe.dll_imports, one bit per check the M18 program makes. */
#define APP_DLL_CALL 0x0001
#define APP_DLL_ORDINAL 0x0002
#define APP_DLL_DATA 0x0004
#define APP_DLL_SHARED_DATA 0x0008
#define APP_DLL_DEPENDENCY 0x0010
#define APP_DLL_STACK_BALANCE 0x0020

/* pe.dll_attach, one bit per check the M18 attach program makes. */
#define APP_ATTACH_ONCE 0x0001
#define APP_ATTACH_ORDER 0x0002
#define APP_ATTACH_RESERVED 0x0004
#define APP_ATTACH_INSTANCE 0x0008
#define APP_ATTACH_STACK_BALANCE 0x0010

/* k32.modules, one bit per check the module lookup program makes. */
#define APP_MODULES_GMH_NULL 0x0001
#define APP_MODULES_GMH_PROGRAM 0x0002
#define APP_MODULES_GMH_NAME 0x0004
#define APP_MODULES_GMH_NO_EXTENSION 0x0008
#define APP_MODULES_GMH_CASE 0x0010
#define APP_MODULES_GMH_DEPENDENCY 0x0020
#define APP_MODULES_GMH_MISSING 0x0040
#define APP_MODULES_GPA_ORDINAL 0x0080
#define APP_MODULES_GPA_MISSING 0x0100
#define APP_MODULES_GPA_BAD_HANDLE 0x0200
#define APP_MODULES_GPA_KERNEL32 0x0400
#define APP_MODULES_FILENAME_DLL 0x0800
#define APP_MODULES_KEEPS_LAST_ERROR 0x1000
#define APP_MODULES_STACK_BALANCE 0x2000

/* k32.loadlibrary, one bit per check the LoadLibraryA program makes. */
#define APP_LOADLIB_LOAD_NULL 0x0001
#define APP_LOADLIB_LOAD_MISSING 0x0002
#define APP_LOADLIB_LOAD_NOT_DLL 0x0004
#define APP_LOADLIB_LOAD_INIT_FAILED 0x0008
#define APP_LOADLIB_LOAD_ATTACH 0x0010
#define APP_LOADLIB_LOAD_TWICE_SAME 0x0020
#define APP_LOADLIB_FREE_KEEPS_LOADED 0x0040
#define APP_LOADLIB_FREE_UNLOADS 0x0080
#define APP_LOADLIB_RELOAD_AFTER_FREE 0x0100
#define APP_LOADLIB_LOAD_STATIC_SAME 0x0200
#define APP_LOADLIB_FREE_STATIC_STAYS 0x0400
#define APP_LOADLIB_FREE_BAD 0x0800
#define APP_LOADLIB_LOAD_KERNEL32 0x1000
#define APP_LOADLIB_STACK_BALANCE 0x2000
#define APP_LOADLIB_LOAD_MANY 0x4000
#define APP_LOADLIB_FREE_BY_THREAD 0x8000

/* k32.handles, one bit per check the handle lifetime program makes. */
#define APP_HANDLES_CLOSE_BAD 0x0001
#define APP_HANDLES_CLOSE_STD_STALE 0x0002
#define APP_HANDLES_CLOSE_TWICE 0x0004
#define APP_HANDLES_SETSTD_BAD_SELECTOR 0x0008
#define APP_HANDLES_SETSTD_REDIRECT 0x0010
#define APP_HANDLES_SETSTD_UNVALIDATED 0x0020
#define APP_HANDLES_FLUSH_OUTPUT 0x0040
#define APP_HANDLES_FLUSH_INPUT_DENIED 0x0080
#define APP_HANDLES_FLUSH_BAD 0x0100
#define APP_HANDLES_SEEK_CHAR 0x0200
#define APP_HANDLES_SEEK_BAD 0x0400
#define APP_HANDLES_KEEPS_LAST_ERROR 0x0800
#define APP_HANDLES_STACK_BALANCE 0x1000

/* k32.widechar, one bit per check the WideCharToMultiByte program makes. */
#define APP_WCTMB_ASCII 0x0001
#define APP_WCTMB_SIZE_QUERY 0x0002
#define APP_WCTMB_TERMINATOR 0x0004
#define APP_WCTMB_INSUFFICIENT 0x0008
#define APP_WCTMB_DEFAULT_CHAR 0x0010
#define APP_WCTMB_CUSTOM_DEFAULT 0x0020
#define APP_WCTMB_CP1252 0x0040
#define APP_WCTMB_CP437 0x0080
#define APP_WCTMB_BAD_CODEPAGE 0x0100
#define APP_WCTMB_BAD_FLAGS 0x0200
#define APP_WCTMB_ACCEPTED_FLAGS 0x0400
#define APP_WCTMB_BAD_BUFFERS 0x0800
#define APP_WCTMB_LAST_ERROR 0x1000
#define APP_WCTMB_STACK_BALANCE 0x2000

/* The same program's checks of the other direction and of CompareStringA (TG27). */
#define APP_MBTOWC 0x4000
#define APP_COMPARE_STRING 0x8000

/* k32.vprotect, one bit per check the VirtualProtect and VirtualQuery program makes. */
#define APP_VPROT_READONLY 0x0001
#define APP_VPROT_RESTORE 0x0002
#define APP_VPROT_NOACCESS_KEEPS 0x0004
#define APP_VPROT_REFUSALS 0x0008
#define APP_VQ_COMMITTED 0x0010
#define APP_VQ_SPLIT 0x0020
#define APP_VQ_RESERVED 0x0040
#define APP_VQ_FREE 0x0080
#define APP_VQ_IMAGE 0x0100
#define APP_VQ_NOACCESS 0x0200
#define APP_VQ_REFUSALS 0x0400
#define APP_VPROT_LAST_ERROR 0x0800
#define APP_VPROT_STACK_BALANCE 0x1000

/*
 * Three pages the program leaves behind for the kernel to inspect after it has
 * exited: read-only, no access and read-write, in that order, the second one
 * holding the pattern. Only the page tables can show what protection is
 * enforced while the program still runs at ring 0 (ADR-055).
 */
#define APP_VPROT_LEFT_BEHIND 0x01000000
#define APP_VPROT_PATTERN 0x5A17C0DE

/* k32.sysinfo, one bit per check the GetSystemInfo and GlobalMemoryStatus program makes. */
#define APP_SYS_PAGE_SIZE 0x0001
#define APP_SYS_GRANULARITY 0x0002
#define APP_SYS_ADDRESSES 0x0004
#define APP_SYS_PROCESSOR 0x0008
#define APP_MEMST_LENGTH 0x0010
#define APP_MEMST_CONSISTENT 0x0020
#define APP_MEMST_TRACKS 0x0040
#define APP_SYS_STACK_BALANCE 0x0080

/*
 * Where the program leaves the last MEMORYSTATUS it was given, for the kernel
 * to compare with its own figures once the program has exited and nothing has
 * changed them since.
 */
#define APP_SYSINFO_LEFT_BEHIND 0x01000000

/*
 * k32.syscall, one bit per check the TG13 program makes of KERNEL32's thunks,
 * which it finds and calls without going through its import table.
 */
#define APP_SYSCALL_IMAGE 0x0001
#define APP_SYSCALL_RESULT 0x0002
#define APP_SYSCALL_PRESERVED 0x0004
#define APP_SYSCALL_STACK_BALANCE 0x0008
#define APP_SYSCALL_WRITE 0x0010
#define APP_SYSCALL_LAST_ERROR 0x0020
#define APP_SYSCALL_SET_LAST_ERROR 0x0040
#define APP_SYSCALL_YIELD_ALONE 0x0080

/*
 * k32.ring3, one bit per check the TG14 program makes of the ring it runs in
 * and of what it can still reach from there.
 */
#define APP_RING3_CODE 0x0001
#define APP_RING3_STACK 0x0002
#define APP_RING3_DATA 0x0004
#define APP_RING3_FLAGS 0x0008
#define APP_RING3_SEH_HEAD 0x0010
#define APP_RING3_STACK_BOUNDS 0x0020
#define APP_RING3_LAST_ERROR 0x0040
#define APP_RING3_KERNEL32_READABLE 0x0080

/*
 * k32.environment, one bit per check the TG15 program makes of its own
 * environment block and of the lookups over it.
 */
#define APP_ENV_PRISTINE 0x0001
#define APP_ENV_FOUND 0x0002
#define APP_ENV_ANY_CASE 0x0004
#define APP_ENV_TOO_SMALL 0x0008
#define APP_ENV_SIZE_QUERY 0x0010
#define APP_ENV_MISSING 0x0020
#define APP_ENV_WHOLE_NAME 0x0040
#define APP_ENV_BAD_POINTERS 0x0080
#define APP_ENV_FREED 0x0100
#define APP_ENV_IN_PLACE 0x0200
#define APP_ENV_STACK_BALANCE 0x0400
#define APP_ENV_SET 0x0800
#define APP_ENV_DELETE 0x1000
#define APP_ENV_SET_REFUSALS 0x2000

/*
 * k32.heap (ADR-099), one bit per check the process heap program makes; the
 * values come from Q17HEAP and Q17BAD.
 */
#define APP_HEAP_HANDLE 0x0001
#define APP_HEAP_SIZES 0x0002
#define APP_HEAP_REUSE 0x0004
#define APP_HEAP_ZERO 0x0008
#define APP_HEAP_REALLOC 0x0010
#define APP_HEAP_BIG 0x0020
#define APP_HEAP_REFUSALS 0x0040
#define APP_HEAP_HEADER 0x0080
#define APP_HEAP_THREADS 0x0100
#define APP_HEAP_STACK_BALANCE 0x0200

/* k32.global (ADR-100), one bit per check the Global and Local memory program makes. */
#define APP_GLOBAL_FIXED 0x0001
#define APP_GLOBAL_MOVEABLE 0x0002
#define APP_GLOBAL_REALLOC 0x0004
#define APP_GLOBAL_DISCARDED 0x0008
#define APP_GLOBAL_REFUSALS 0x0010
#define APP_GLOBAL_LOCAL 0x0020
#define APP_GLOBAL_COMPACT 0x0040
#define APP_GLOBAL_STACK_BALANCE 0x0080
#define APP_GLOBAL_GROWN 0x0100

/*
 * process.isolation, one bit per check each of the two TG15 programs makes
 * after handing the CPU back: its page at APP_ISOLATION_ADDRESS, the same
 * address in both, the registers the gate preserves, and its DLL's own count.
 * It hands the CPU back APP_ISOLATION_ROUNDS times.
 */
#define APP_ISOLATION_ADDRESS 0x01000000UL
#define APP_ISOLATION_ROUNDS 4UL

#define APP_ISOLATION_ALLOCATED 0x0001
#define APP_ISOLATION_SENTINEL 0x0002
#define APP_ISOLATION_COUNT 0x0004
#define APP_ISOLATION_REGISTERS 0x0008
#define APP_ISOLATION_DLL_INSTANCE 0x0010

/*
 * The sched.* tests, one bit per check each thread of the TG16 program makes
 * of what a yield gave back to it. The primary thread exits with its own bits,
 * the worker returns its own, and the kernel reads each. Both take
 * APP_SCHED_ROUNDS turns on a counter they share, the primary first.
 */
#define APP_SCHED_ROUNDS 4UL

/* How many yields a thread waits for its turn before it stops believing in it. */
#define APP_SCHED_WAIT_LIMIT 1000UL

/*
 * The page each process commits at the same address for its own sentinel,
 * which both of its threads check after every yield.
 */
#define APP_SCHED_ADDRESS 0x01000000UL

/* What the controller passes the worker, which checks that it arrived. */
#define APP_SCHED_WORKER_ARGUMENT 0x5CED0001UL

#define APP_SCHED_SHARED 0x0001
#define APP_SCHED_REGISTERS 0x0002
#define APP_SCHED_STACK 0x0004
#define APP_SCHED_BLOCK 0x0008
#define APP_SCHED_LAST_ERROR 0x0010
#define APP_SCHED_ARGUMENT 0x0020
#define APP_SCHED_OWN_BLOCKS 0x0040
#define APP_SCHED_SENTINEL 0x0080

/*
 * The sched.x87 tests (TG17, ADR-061): the same two threads, each with its
 * own control word and three values of its own on the x87 stack, taking
 * APP_X87_ROUNDS turns and checking all of it after every switch. The worker
 * gets APP_SCHED_WORKER_ARGUMENT, as in the scheduler program.
 */
#define APP_X87_ROUNDS 4UL

#define APP_X87_CLEAN_START 0x0001
#define APP_X87_CONTROL 0x0002
#define APP_X87_STACK 0x0004
#define APP_X87_ROUNDING 0x0008
#define APP_X87_ARGUMENT 0x0010
#define APP_X87_EMPTIED 0x0020

/*
 * The timer.tick test (TG17): the program spins in ring 3 until the tick
 * count it reads through the private SYSCALL_TICKS has moved on by
 * APP_TICKS_WANTED, which it can only do if the timer is running.
 */
#define APP_TICKS_WANTED 5UL

#define APP_TICKS_ADVANCED 0x0001
#define APP_TICKS_MONOTONIC 0x0002

/*
 * The sched.preempt tests (TG17): two threads spinning with no call into
 * the kernel at all, each until both counters have reached APP_SPIN_COUNT
 * and it has seen the other's move APP_SPIN_TURNS times while it ran, which
 * only preemption can bring about. The primary thread commits
 * APP_SCHED_ADDRESS with its SENTINEL first, as the scheduler program does,
 * and the worker gets APP_SCHED_WORKER_ARGUMENT.
 */
#define APP_SPIN_COUNT 1000UL
#define APP_SPIN_TURNS 3UL

#define APP_SPIN_PROGRESS 0x0001
#define APP_SPIN_REGISTERS 0x0002
#define APP_SPIN_BLOCK 0x0004
#define APP_SPIN_SENTINEL 0x0008
#define APP_SPIN_ARGUMENT 0x0010

/*
 * sched.park_storm (ADR-353): the program parks, giving the controller back
 * control, APP_PARK_STORM_TURNS times in a row, then exits with
 * APP_PARK_STORM_DONE.
 */
#define APP_PARK_STORM_TURNS 500000UL
#define APP_PARK_STORM_DONE 0x00005707UL

/*
 * The sched.wait tests (TG17): the primary thread waits, through the private
 * SYSCALL_WAIT_THREAD, for the worker the controller starts with its own TID
 * as its argument, while the worker takes APP_WAIT_ROUNDS yields and checks
 * that the primary never got back from its wait meanwhile.
 */
#define APP_WAIT_ROUNDS 8UL

/* What the wait gives for a thread it cannot wait for (THREAD_WAIT_FAILED). */
#define APP_WAIT_FAILED 0xFFFFFFFFUL

#define APP_WAIT_REFUSED 0x0001
#define APP_WAIT_RESULT 0x0002
#define APP_WAIT_ENDED 0x0004
#define APP_WAIT_HELD 0x0008

/*
 * The thread.* tests (TG18): a program that makes its own threads through
 * CreateThread and checks the Win32 surface over them. The primary thread
 * gathers every bit, its workers' included, and exits with them.
 */
#define APP_THREADS_CYCLES 40UL
#define APP_THREADS_EXIT_THREAD_CODE 77UL

/* What the primary thread passes to ExitThread in the EXIT_LAST variant. */
#define APP_THREADS_PRIMARY_EXIT 0x0000DEADUL

#define APP_THREADS_CREATED 0x0001
#define APP_THREADS_STILL_ACTIVE 0x0002
#define APP_THREADS_EXIT_CODE 0x0004
#define APP_THREADS_EXIT_THREAD 0x0008
#define APP_THREADS_BAD_HANDLE 0x0010
#define APP_THREADS_STACKS 0x0020
#define APP_THREADS_CYCLES_DONE 0x0040
#define APP_THREADS_FLAGS 0x0080
#define APP_THREADS_ARGUMENT 0x0100

/*
 * The thread.timeout test (TG18): a wait that runs out on a thread that never
 * ends, with every thread blocked meanwhile, and one that ends long before
 * its deadline.
 */
#define APP_TIMEOUT_MILLISECONDS 45UL
#define APP_TIMEOUT_TICKS 5UL

#define APP_TIMEOUT_EXPIRED 0x0001
#define APP_TIMEOUT_WAITED 0x0002
#define APP_TIMEOUT_STILL_ACTIVE 0x0004
#define APP_TIMEOUT_SIGNALLED 0x0008
#define APP_TIMEOUT_POLLED 0x0010
/* k32.lstr, one bit per check the lstr program makes (TG27). */
#define APP_LSTR_LENGTH 0x0001
#define APP_LSTR_COPY 0x0002
#define APP_LSTR_JOIN 0x0004
#define APP_LSTR_COMPARE 0x0008
#define APP_LSTR_LAST_ERROR 0x0010
#define APP_LSTR_STACK_BALANCE 0x0020
#define APP_LSTR_WORD_SORT 0x0040
#define APP_LSTR_COPY_LIMITED 0x0080
#define APP_LSTR_WIDE_LENGTH 0x0100

/*
 * k32.w95stubs, one bit per check the stub program makes over every name
 * Windows 95 exports only as a failing stub (G1).
 */
#define APP_W95STUBS_ANSWERS 0x0001
#define APP_W95STUBS_ERRORS 0x0002
#define APP_W95STUBS_STACK_BALANCE 0x0004
#define APP_W95STUBS_INVALID 0x0008

/*
 * advapi32.w95stubs, one bit per check the security program makes over
 * ADVAPI32's calls Windows 95 exports only as failing stubs (acrobat-setup;
 * the service manager's and the wide registry calls, win32-gaps).
 */
#define APP_ADVSTUBS_ANSWERS 0x0001
#define APP_ADVSTUBS_TRUE_PAIR 0x0002
#define APP_ADVSTUBS_ERRORS 0x0004
#define APP_ADVSTUBS_UNWRITTEN 0x0008
#define APP_ADVSTUBS_STACK_BALANCE 0x0010
#define APP_ADVSTUBS_SERVICE_AND_WIDE 0x0020

/* k32.badptr, one bit per check the pointer-check program makes (G1). */
#define APP_BADPTR_READ 0x0001
#define APP_BADPTR_WRITE 0x0002
#define APP_BADPTR_CODE 0x0004
#define APP_BADPTR_STACK_BALANCE 0x0008

/* k32.privheap, one bit per check the private-heap program makes (G1). */
#define APP_PRIVHEAP_GROWABLE 0x0001
#define APP_PRIVHEAP_BOUNDED 0x0002
#define APP_PRIVHEAP_DESTROY 0x0004
#define APP_PRIVHEAP_VALIDATE 0x0008
#define APP_PRIVHEAP_CRITSEC 0x0010
#define APP_PRIVHEAP_STACK_BALANCE 0x0020
#define APP_PRIVHEAP_FAR 0x0040

/* k32.procsetup, one bit per check the process set-up program makes (G1). */
#define APP_PROCSETUP_PSEUDO 0x0001
#define APP_PROCSETUP_DUPLICATE 0x0002
#define APP_PROCSETUP_HANDLE_COUNT 0x0004
#define APP_PROCSETUP_MODES 0x0008
#define APP_PROCSETUP_COMMAND_LINE_W 0x0010
#define APP_PROCSETUP_DEBUG_STRING 0x0020
#define APP_PROCSETUP_STACK_BALANCE 0x0040
#define APP_PROCSETUP_PROCESS_WAIT 0x0080

/* app_spawn.c (T1): what CreateProcessA gave, and what each child ended with (Q54PROC). */
#define APP_SPAWN_ENDED 0x0001
#define APP_SPAWN_RUNNING 0x0002
#define APP_SPAWN_REFUSED 0x0004
#define APP_SPAWN_COMMAND_ONLY 0x0008
#define APP_SPAWN_FAULTED 0x0010
#define APP_SPAWN_MANY 0x0020
#define APP_SPAWN_COMMAND_LINE 0x0040
#define APP_SPAWN_LEFT_BEHIND 0x0080
#define APP_SPAWN_STACK_BALANCE 0x0100
#define APP_SPAWN_STARTUP 0x0200
#define APP_SPAWN_ENVIRONMENT 0x0400
#define APP_SPAWN_DIRECTORY 0x0800
#define APP_SPAWN_INHERIT 0x1000
#define APP_SPAWN_DUPLICATE 0x2000
#define APP_SPAWN_TERMINATE 0x4000
#define APP_SPAWN_SUSPENDED 0x8000

/* app_spawn.c /control (T1): the calls the first sixteen bits have no room for. */
#define APP_SPAWN_CONTROL_WINEXEC 0x0001
#define APP_SPAWN_CONTROL_STACK_BALANCE 0x0002
#define APP_SPAWN_CONTROL_OPEN 0x0004
#define APP_SPAWN_CONTROL_POOL 0x0008
#define APP_SPAWN_CONTROL_SLOT_KEPT 0x0010
#define APP_SPAWN_CONTROL_THREAD_HANDLE 0x0020
#define APP_SPAWN_CONTROL_LONG_LINE 0x0040
#define APP_SPAWN_CONTROL_LOADMODULE 0x0080
#define APP_SPAWN_CONTROL_WAIT_HELD 0x0100

/*
 * k32.systime, one bit per check the system time program makes (G1). The
 * harness starts the clock at 2026-10-31 13:05:09, a Saturday.
 */
#define APP_SYSTIME_ZONE 0x0001
#define APP_SYSTIME_SYSTEM 0x0002
#define APP_SYSTIME_FILE_TIME 0x0004
#define APP_SYSTIME_REFUSED 0x0008
#define APP_SYSTIME_STACK_BALANCE 0x0010
#define APP_SYSTIME_DOS_CARRIED 0x0020
#define APP_SYSTIME_SET 0x0040

/* k32.nlsmore, one bit per check the locale program makes (G1). */
#define APP_NLSMORE_TYPES 0x0001
#define APP_NLSMORE_MAP 0x0002
#define APP_NLSMORE_VALID 0x0004
#define APP_NLSMORE_STACK_BALANCE 0x0008

/* k32.wordpad, one bit per check the program of WordPad's KERNEL32 calls makes. */
#define APP_K32_WORDPAD_VERSION 0x0001
#define APP_K32_WORDPAD_DATES 0x0002
#define APP_K32_WORDPAD_TIMES 0x0004
#define APP_K32_WORDPAD_NUMBERS 0x0008
#define APP_K32_WORDPAD_STACK_BALANCE 0x0010

/* k32.files2, one bit per check the disk, console and process program makes (G1). */
#define APP_FILES2_PATHS 0x0001
#define APP_FILES2_DISK 0x0002
#define APP_FILES2_CONSOLE 0x0004
#define APP_FILES2_PROCESSES 0x0008
#define APP_FILES2_STACK_BALANCE 0x0010
#define APP_FILES2_CONSOLE_W 0x0020

/* k32.console, one bit per check the console program makes (T7). */
#define APP_CONSOLE_OPEN 0x0001
#define APP_CONSOLE_MODES 0x0002
#define APP_CONSOLE_WRITE 0x0004
#define APP_CONSOLE_CLOSE 0x0008
#define APP_CONSOLE_INFO 0x0010
#define APP_CONSOLE_TITLE 0x0020
#define APP_CONSOLE_TEXT 0x0040
#define APP_CONSOLE_FILL 0x0080
#define APP_CONSOLE_SCROLL 0x0100
#define APP_CONSOLE_CELLS 0x0200
#define APP_CONSOLE_BUFFERS 0x0400
#define APP_CONSOLE_CON_NAMES 0x0800
#define APP_CONSOLE_STACK_BALANCE 0x8000

/* k32.console_input, one bit per check the console input program makes (T7). */
#define APP_CONSOLE_INPUT_RECORDS 0x0001
#define APP_CONSOLE_INPUT_WAIT 0x0002
#define APP_CONSOLE_INPUT_COOKED 0x0004
#define APP_CONSOLE_INPUT_RAW 0x0008
#define APP_CONSOLE_INPUT_END 0x0010
#define APP_CONSOLE_INPUT_CONSTANTS 0x0020
#define APP_CONSOLE_INPUT_STACK_BALANCE 0x0040

/* k32.console_life, one bit per check the console life program makes (T7). */
#define APP_CONSOLE_LIFE_ALLOC_REFUSED 0x0001
#define APP_CONSOLE_LIFE_FREE 0x0002
#define APP_CONSOLE_LIFE_ALLOC 0x0004
#define APP_CONSOLE_LIFE_CHILDREN 0x0008
#define APP_CONSOLE_LIFE_INHERIT 0x0010
#define APP_CONSOLE_LIFE_HANDLERS 0x0020
#define APP_CONSOLE_LIFE_STACK_BALANCE 0x0040

/* k32.console_ctrl, one bit per check the control event program makes (T7). */
#define APP_CONSOLE_CTRL_HANDLER 0x0001
#define APP_CONSOLE_CTRL_ORDER 0x0002
#define APP_CONSOLE_CTRL_DEFAULT 0x0004
#define APP_CONSOLE_CTRL_IGNORED 0x0008
#define APP_CONSOLE_CTRL_BAD 0x0010
#define APP_CONSOLE_CTRL_STACK_BALANCE 0x0020

/* console.shown, one bit per check the shown console program makes (T7). */
#define APP_SHOWN_OUTPUTS 0x0001
#define APP_SHOWN_INPUT_CONSOLE 0x0002
#define APP_SHOWN_INPUT_FILE 0x0004
#define APP_SHOWN_TITLE 0x0008
#define APP_SHOWN_HALF 0x0010
#define APP_SHOWN_STACK_BALANCE 0x0020

/* console.view, one bit per check the program shown with a window makes (T7). */
#define APP_VIEW_WINDOW 0x0001
#define APP_VIEW_OWNER 0x0002
#define APP_VIEW_TITLE 0x0004
#define APP_VIEW_RETITLED 0x0008
#define APP_VIEW_STACK_BALANCE 0x0010

/* console.window, one bit per check the windowed program with a console makes (T7). */
#define APP_WINDOW_ALLOC 0x0001
#define APP_WINDOW_FOUND 0x0002
#define APP_WINDOW_OWNER 0x0004
#define APP_WINDOW_CLASS 0x0008
#define APP_WINDOW_PLACED 0x0010
#define APP_WINDOW_FOREGROUND 0x0020
#define APP_WINDOW_LINGERS 0x0040
#define APP_WINDOW_STACK_BALANCE 0x0080
#define APP_WINDOW_TOOLBAR 0x0100

/* console.fonts, one bit per check the console font program makes (D2). */
#define APP_FONTS_FOUND 0x0001
#define APP_FONTS_LIST 0x0002
#define APP_FONTS_BOX 0x0004
#define APP_FONTS_DROPPED 0x0008
#define APP_FONTS_DROPS 0x0010
#define APP_FONTS_SIZED 0x0020
#define APP_FONTS_SET_INERT 0x0040
#define APP_FONTS_AUTO_KEEPS 0x0080
#define APP_FONTS_KEYS_BACK 0x0100
#define APP_FONTS_LIMITS 0x0200
#define APP_FONTS_STACK_BALANCE 0x0400
#define APP_FONTS_AUTO_FOLLOWS 0x0800
#define APP_FONTS_CHOSEN_STAYS 0x1000
#define APP_FONTS_LARGEST_STAYS 0x2000

/* console.auto, one bit per check the console start program makes (D2). */
#define APP_AUTO_FOUND 0x0001
#define APP_AUTO_START 0x0002
#define APP_AUTO_STACK_BALANCE 0x0004

/* console.keys and console.keys_ctrl, one bit per check the keys program makes (T7). */
#define APP_KEYS_RECORDS 0x0001
#define APP_KEYS_CTRL_EVENT 0x0002
#define APP_KEYS_VIEW_KEPT 0x0004
#define APP_KEYS_STACK_BALANCE 0x0008
#define APP_KEYS_REFUSED 0x0010

/* gui.keybd_wake: a key typed while the typist waits reaches another thread's window. */
#define APP_KEYBD_WAKE_REACHED 0x0001
#define APP_KEYBD_WAKE_ENDED 0x0002

/* gui.foreign_window: what the window's owner heard, and what the mover found (T7). */
#define APP_FOREIGN_OWNER_ACTIVATED 0x0001
#define APP_FOREIGN_OWNER_FOCUSED 0x0002
#define APP_FOREIGN_OWNER_MOVED 0x0004
#define APP_FOREIGN_MOVER_FOUND 0x0001
#define APP_FOREIGN_MOVER_FOREGROUND 0x0002
#define APP_FOREIGN_MOVER_PLACED 0x0004

/* k32.privprofile, one bit per check the private profile program makes (G1). */
#define APP_PRIVPROFILE_DEFAULTS 0x0001
#define APP_PRIVPROFILE_STRINGS 0x0002
#define APP_PRIVPROFILE_LISTS 0x0004
#define APP_PRIVPROFILE_NUMBERS 0x0008
#define APP_PRIVPROFILE_FILES 0x0010
#define APP_PRIVPROFILE_STACK_BALANCE 0x0020
#define APP_PRIVPROFILE_WINDOWS 0x0040
#define APP_PRIVPROFILE_SYSTEM 0x0080
#define APP_PRIVPROFILE_SECTION 0x0100

/* k32.format_message, one bit per check the program formatting REGEDIT's messages makes. */
#define APP_FORMAT_STRING 0x0001
#define APP_FORMAT_SYSTEM 0x0002
#define APP_FORMAT_MODULE 0x0004
#define APP_FORMAT_BUFFER 0x0008
#define APP_FORMAT_COMPUTER 0x0010
#define APP_FORMAT_STACK_BALANCE 0x0020

/* k32.resdata, one bit per check the resource data program makes (G1). */
#define APP_RESDATA_FOUND 0x0001
#define APP_RESDATA_MISSING 0x0002
#define APP_RESDATA_NULLS 0x0004
#define APP_RESDATA_STACK_BALANCE 0x0008
#define APP_RESDATA_LANGUAGES 0x0010
#define APP_RESDATA_EX_LANGUAGES 0x0020

/*
 * k32.movefileex, one bit per check the MoveFileExA program makes
 * (acrobat-setup): every flag refused, NULL names, unreadable names.
 */
#define APP_MOVEFILEEX_FLAGS 0x0001
#define APP_MOVEFILEEX_NULLS 0x0002
#define APP_MOVEFILEEX_UNREADABLE 0x0004
#define APP_MOVEFILEEX_STACK_BALANCE 0x0008

/* k32.muldiv, one bit per check the MulDiv program makes (G1). */
#define APP_MULDIV_ROUNDED 0x0001
#define APP_MULDIV_REFUSED 0x0002
#define APP_MULDIV_LAST_ERROR 0x0004
#define APP_MULDIV_STACK_BALANCE 0x0008

/*
 * k32.localtime, one bit per check the local time program makes (NP1). The
 * harness starts the clock at 2026-10-31 13:05:09, a Saturday.
 */
#define APP_LOCALTIME_DATE 0x0001
#define APP_LOCALTIME_WEEKDAY 0x0002
#define APP_LOCALTIME_TIME 0x0004
#define APP_LOCALTIME_MILLISECONDS 0x0008
#define APP_LOCALTIME_STEADY 0x0010
#define APP_LOCALTIME_EXACT_SIZE 0x0020
#define APP_LOCALTIME_LAST_ERROR 0x0040
#define APP_LOCALTIME_STACK_BALANCE 0x0080

/* k32.locale, one bit per check the locale program makes (NP1). */
#define APP_LOCALE_INFO 0x0001
#define APP_LOCALE_INFO_SIZES 0x0002
#define APP_LOCALE_INFO_REFUSALS 0x0004
#define APP_LOCALE_DATES 0x0008
#define APP_LOCALE_DATE_REFUSALS 0x0010
#define APP_LOCALE_TIMES 0x0020
#define APP_LOCALE_TIME_NOW 0x0040
#define APP_LOCALE_LAST_ERROR 0x0080
#define APP_LOCALE_STACK_BALANCE 0x0100

/* k32.files, one bit per check the files program makes (NP1). */
#define APP_FILES_OPEN 0x0001
#define APP_FILES_CREATE 0x0002
#define APP_FILES_NAMES 0x0004
#define APP_FILES_HANDLES 0x0008
#define APP_FILES_STACK_BALANCE 0x0010

/* The same program's Sleep and GetTickCount checks (TG27). */
#define APP_TIMEOUT_SLEPT 0x0020
#define APP_TIMEOUT_TICK_COUNT 0x0040
#define APP_TIMEOUT_SLEEP_ZERO 0x0080
#define APP_TIMEOUT_SLEEP_ORDER 0x0100

/*
 * thread.timeout_busy's bits (ADR-351): the long call took ticks enough; the
 * sleeper woke before the call returned to the program, not early, and after
 * the call began; among spinners, it woke at all.
 */
#define APP_TIMEOUT_BUSY_CALL_TICKS 12UL
#define APP_TIMEOUT_BUSY_CALL_LONG 0x0001
#define APP_TIMEOUT_BUSY_BEFORE_RETURN 0x0002
#define APP_TIMEOUT_BUSY_NOT_EARLY 0x0004
#define APP_TIMEOUT_BUSY_IN_CALL 0x0008
#define APP_TIMEOUT_BUSY_SPINNERS 0x0010

/*
 * sched.kernel_switch's bits (ADR-352): the thread switched away inside the
 * kernel kept its x87 state, and switched with its own space and with the
 * kernel's, the lock kept and the sibling run each time; inside a section no
 * switch may cut, none was made.
 */
#define APP_KSWITCH_TURNS 3UL
#define APP_KSWITCH_CONTROL 0x0F7FU
#define APP_KSWITCH_X87 0x0001
#define APP_KSWITCH_SIBLING_RAN 0x0002
#define APP_KSWITCH_SPACE 0x0004
#define APP_KSWITCH_UNCUT 0x0008

/*
 * sched.kernel_lock's bits (ADR-350): the probes' bodies one at a time, in
 * the order the waiters came, the lock handed round them before a thread
 * queued earlier; each faulting waiter told its own fault's address.
 */
#define APP_KLOCK_EXCLUSIVE 0x0001
#define APP_KLOCK_FIFO 0x0002
#define APP_KLOCK_HANDOFF_FIRST 0x0004
#define APP_KLOCK_FAULT_ADDRESS 0x0008

/* sched.kernel_lock_exit's: the other process's waiter was served. */
#define APP_KLOCK_EXIT_SERVED 0x0001

/*
 * sched.kernel_time's bits (ADR-351): a second by the clock held no more
 * than so many copies, each a long kernel call; the ticks it counted were
 * about a second's. A kernel that kept one tick a call would count no more
 * than the copies, fewer than half the ticks wanted.
 */
#define APP_KTIME_CALLS_LIMIT 24UL
#define APP_KTIME_TICKS_WANTED 50UL
#define APP_KTIME_TICKS_LIMIT 150UL
#define APP_KTIME_CALLS_LONG 0x0001
#define APP_KTIME_TICKS_KEPT 0x0002
#define APP_KTIME_INTERLEAVED 0x0004

/*
 * sched.kernel_preempt's bits (ADR-352): the copy spanned so many ticks, and
 * each spinner took so many turns while it lasted.
 */
#define APP_KPREEMPT_CALL_TICKS 24UL
#define APP_KPREEMPT_TURNS 4UL
#define APP_KPREEMPT_CALL_LONG 0x0001
#define APP_KPREEMPT_TURNS_TAKEN 0x0002

/* thread.interlocked's bits (ADR-353): no increment lost; no token lost or doubled. */
#define APP_INTERLOCKED_INCREMENTS 0x0001
#define APP_INTERLOCKED_TOKENS 0x0002

/* sched.torture's bits (ADR-354): each kind of thread's own check of its work. */
#define APP_TORTURE_MEMORY 0x0001
#define APP_TORTURE_COPIES 0x0002
#define APP_TORTURE_INTERLOCKED 0x0004
#define APP_TORTURE_EVENTS 0x0008
#define APP_TORTURE_SECTIONS 0x0010
#define APP_TORTURE_CHILDREN 0x0020
#define APP_TORTURE_KILLS 0x0040
#define APP_TORTURE_RUNNING 0x0080

/*
 * The thread.tls test (TG18): two threads with values of their own in the
 * same slots, kept across APP_TLS_ROUNDS turns each.
 */
#define APP_TLS_ROUNDS 8UL
#define APP_TLS_SLOTS 64UL

#define APP_TLS_ALLOCATED 0x0001
#define APP_TLS_NEW_THREAD_ZERO 0x0002
#define APP_TLS_PER_THREAD 0x0004
#define APP_TLS_REALLOC_ZERO 0x0008
#define APP_TLS_BAD_INDEX 0x0010
#define APP_TLS_LAST_ERROR 0x0020
#define APP_TLS_EXHAUSTED 0x0040
#define APP_TLS_ANY_SLOT 0x0080

/*
 * The thread.critsec test (TG18): two threads each add APP_CRITSEC_ROUNDS to
 * one counter, a read and a write with a yield between them, inside one
 * critical section.
 */
#define APP_CRITSEC_ROUNDS 16UL

#define APP_CRITSEC_INITIALIZED 0x0001
#define APP_CRITSEC_EXCLUSIVE 0x0002
#define APP_CRITSEC_RECURSION 0x0004
#define APP_CRITSEC_FIELDS 0x0008
#define APP_CRITSEC_NOT_OWNER 0x0010
#define APP_CRITSEC_FREED 0x0020
#define APP_CRITSEC_DELETED 0x0040
#define APP_CRITSEC_REINITIALIZED 0x0080
#define APP_CRITSEC_MANY 0x0100

/*
 * The thread.critsec_fought test: four threads at one section with every
 * quantum cut short, none of which met another inside, and none of whose
 * additions was lost.
 */
#define APP_CRITSEC_FOUGHT_ALONE 0x0001
#define APP_CRITSEC_FOUGHT_COUNTED 0x0002

/*
 * The user.copy_lifetime test (TG20): what the copy probe copied in survives
 * the program scribbling over it from a callback and from another thread,
 * and the copy out checks its destination again. That the other thread did
 * scribble while the kernel held its copy is a check of its own.
 */
#define APP_COPY_CALLBACK 0x0001
#define APP_COPY_BLOCK 0x0002
#define APP_COPY_REVALIDATED 0x0004
#define APP_COPY_REFUSED 0x0008
#define APP_COPY_SCRIBBLED 0x0010

/*
 * The handle.stale test (TG20): a thread handle's slot is reused, and the
 * closed value must name nothing, not the thread in the slot now.
 */
#define APP_HANDLE_REUSED 0x0001
#define APP_HANDLE_DISTINCT 0x0002
#define APP_HANDLE_STALE_REFUSED 0x0004
#define APP_HANDLE_NEW_WORKS 0x0008
#define APP_HANDLE_TYPE_CHECKED 0x0010

/*
 * The thread.fault_isolated test (TG18): where the bad thread writes, the
 * start of the kernel's image through the supervisor direct map, and what.
 */
#define APP_THREAD_FAULT_ADDRESS 0xC0100000UL
#define APP_THREAD_FAULT_VALUE 0xBADBADUL

/*
 * The gui.create test (TG22): windows are created, refused, shown and
 * destroyed the ways Windows 95 was measured doing it (Q01CREAT, Q02CFAIL,
 * Q07HANDL).
 */
#define APP_GUI_CREATE_ORDER 0x0001
#define APP_GUI_CREATE_STRUCT 0x0002
#define APP_GUI_NCCREATE_REFUSED 0x0004
#define APP_GUI_CREATE_FAILED 0x0008
#define APP_GUI_DESTROY_IN_CREATE 0x0010
#define APP_GUI_CLASS_RULES 0x0020
#define APP_GUI_SHOW 0x0040
#define APP_GUI_TITLE 0x0080
#define APP_GUI_DEFAULTS 0x0100
#define APP_GUI_DESTROY 0x0200
#define APP_GUI_STALE 0x0400
#define APP_GUI_CLOSE_DESTROYS 0x0800
#define APP_GUI_CURSORS 0x1000

/*
 * The gui.class_module test (comdlg32): a local class is its module's, so a
 * DLL may register a name its program registered too, and a global class of
 * the name serves a module that registered none (ADR-236).
 */
#define APP_CLASS_MODULE_BOTH 0x0001
#define APP_CLASS_MODULE_OWN 0x0002
#define APP_CLASS_MODULE_INFO 0x0004
#define APP_CLASS_MODULE_GLOBAL 0x0008

/*
 * The gui.messages test (TG22): messages come out in Windows 95's order, and
 * timers, TIMERPROCs and a post from another thread behave as it measured
 * (Q04QUIT, Q05TIMER).
 */
#define APP_GUI_TIMER_IDS 0x0001
#define APP_GUI_POSTED_THEN_QUIT 0x0002
#define APP_GUI_TIMER_FIRES 0x0004
#define APP_GUI_TIMER_PROC 0x0008
#define APP_GUI_WOKEN 0x0010
#define APP_GUI_REFUSALS 0x0020

/*
 * The gui.edges test (TG22): what a careless program hands the window system
 * is refused without harm.
 */
#define APP_GUI_EDGE_BAD_MSG 0x0001
#define APP_GUI_EDGE_PAINTED 0x0002
#define APP_GUI_EDGE_STALE_DC 0x0004
#define APP_GUI_EDGE_REFUSED 0x0008
#define APP_GUI_EDGE_OUTSIDE 0x0010

/*
 * The gui.queries test (TG27): what a program asks about its own windows,
 * and the capture, PeekMessageA and CallWindowProcA.
 */
#define APP_GUI_QUERY_CAPTURE 0x0001
#define APP_GUI_QUERY_MAP 0x0002
#define APP_GUI_QUERY_PEEK 0x0004
#define APP_GUI_QUERY_UPDATE 0x0008
#define APP_GUI_QUERY_CLASS 0x0010
#define APP_GUI_QUERY_CALL 0x0020
#define APP_GUI_QUERY_NAMES 0x0040
#define APP_GUI_QUERY_GDI 0x0080

/*
 * The gui.about test (TG27): ShellAboutA and MessageBoxA answered from the
 * keyboard, and the owner given the foreground back.
 */
#define APP_GUI_ABOUT_ANSWER 0x0001
#define APP_GUI_ABOUT_ESCAPE 0x0002
#define APP_GUI_ABOUT_ENTER 0x0004
#define APP_GUI_ABOUT_OWNER 0x0008
#define APP_GUI_ABOUT_DIALOG_CLASS 0x0010
#define APP_GUI_ABOUT_LONG_TEXT 0x0020
#define APP_GUI_ABOUT_ICON 0x0040
#define APP_GUI_ABOUT_HELP_QUIET 0x0080
#define APP_GUI_ABOUT_HELP_SHOWN 0x0100
#define APP_GUI_ABOUT_PREFIX 0x0200
#define APP_GUI_ABOUT_WIDEST 0x0400
#define APP_GUI_ABOUT_SAVE_PROMPT 0x0800
#define APP_GUI_ABOUT_SHELL_BOX 0x1000
#define APP_GUI_ABOUT_SHELL_ESCAPE 0x2000
#define APP_GUI_ABOUT_BOX_OWNED 0x4000
#define APP_GUI_ABOUT_BOX_TEXT 0x8000

/* gui.strings, one bit per check the USER32 strings program makes (NP1). */
#define APP_USER_STRINGS_CHAR_STEPS 0x0001
#define APP_USER_STRINGS_MESSAGE_NAMES 0x0002
#define APP_USER_STRINGS_WSPRINTF 0x0004
#define APP_USER_STRINGS_WVSPRINTF 0x0008
#define APP_USER_STRINGS_LAST_ERROR 0x0010
#define APP_USER_STRINGS_STACK_BALANCE 0x0020

/* gui.windows, one bit per check the USER32 windows program makes (NP1). */
#define APP_USER_WINDOWS_LONGS 0x0001
#define APP_USER_WINDOWS_SUBCLASS 0x0002
#define APP_USER_WINDOWS_ITEMS 0x0004
#define APP_USER_WINDOWS_POINTS 0x0008
#define APP_USER_WINDOWS_ACTIVATION 0x0010
#define APP_USER_WINDOWS_TABS 0x0020
#define APP_USER_WINDOWS_END_DIALOG 0x0040
#define APP_USER_WINDOWS_QUERIES 0x0080
#define APP_USER_WINDOWS_OWNED 0x0100
#define APP_USER_WINDOWS_SYSTEM_MENU 0x0200
#define APP_USER_WINDOWS_WALK 0x0400
#define APP_USER_WINDOWS_NESTED 0x0800

/* gui.scroll_api, one bit per check the scroll bar program makes (NP3). */
#define APP_GUI_SCROLL_DEFAULTS 0x0001
#define APP_GUI_SCROLL_RULES 0x0002
#define APP_GUI_SCROLL_SHOWN 0x0004
#define APP_GUI_SCROLL_ENABLE 0x0008
#define APP_GUI_SCROLL_HITS 0x0010
#define APP_GUI_SCROLL_REFUSED 0x0020
#define APP_GUI_SCROLL_OLD_SIZE 0x0040

/* gui.clipboard, the first program's bits and the second's (NP4). */
#define APP_GUI_CLIP_RULES 0x0001
#define APP_GUI_CLIP_SET 0x0002
#define APP_GUI_CLIP_MADE 0x0004
#define APP_GUI_CLIP_OWNER 0x0008
#define APP_GUI_CLIP_TOLD 0x0010
#define APP_GUI_CLIP_HELD 0x0001
#define APP_GUI_CLIP_READ 0x0002
#define APP_GUI_CLIP_EMPTIED 0x0004
#define APP_GUI_CLIP_KEPT 0x0008
#define APP_GUI_CLIP_BOX 0x0010
#define APP_GUI_CLIP_LEFT 0x0020

/*
 * gui.clipboard_formats (ADR-249): the first program puts a format of its own,
 * a DIB and a palette; the second reads them and puts a bitmap.
 */
#define APP_CLIPF_SET 0x0001
#define APP_CLIPF_REFUSED 0x0002
#define APP_CLIPF_ORDER 0x0004
#define APP_CLIPF_BYTES 0x0008
#define APP_CLIPF_BITMAP 0x0010
#define APP_CLIPF_NAMES 0x0020

#define APP_CLIPS_KEPT 0x0001
#define APP_CLIPS_BYTES 0x0002
#define APP_CLIPS_PALETTE 0x0004
#define APP_CLIPS_BITMAP 0x0008
#define APP_CLIPS_DIB 0x0010
#define APP_CLIPS_FROM_BITMAP 0x0020
#define APP_CLIPS_EMPTIED 0x0040
#define APP_CLIPS_NAMES 0x0080
#define APP_CLIPS_MANY 0x0100
#define APP_CLIPS_BIG 0x0200
#define APP_CLIPS_LONG_TEXT 0x0400

/* The right button program (gui.right_click). */
#define APP_RIGHT_CLICK_RIGHT 0x0001
#define APP_RIGHT_CLICK_MIDDLE 0x0002
#define APP_RIGHT_CLICK_KEY_STATE 0x0004
#define APP_RIGHT_CLICK_DOUBLE 0x0008
#define APP_RIGHT_CLICK_CHILD 0x0010
#define APP_RIGHT_CLICK_NON_CLIENT 0x0020
#define APP_RIGHT_CLICK_CONTEXT 0x0040
#define APP_RIGHT_CLICK_CONTEXT_CHILD 0x0080
#define APP_RIGHT_CLICK_CONTEXT_ONLY 0x0100
#define APP_RIGHT_CLICK_CONTEXT_KEYS 0x0200
#define APP_RIGHT_CLICK_CONTEXT_CAPTION 0x0400
#define APP_RIGHT_CLICK_EDIT_UNDO 0x0800

/* The system menu program (gui.system_menu). */
#define APP_SYSTEM_MENU_CAPTION 0x0001
#define APP_SYSTEM_MENU_ICON 0x0002
#define APP_SYSTEM_MENU_CLOSE 0x0004
#define APP_SYSTEM_MENU_CHOICE 0x0008
#define APP_SYSTEM_MENU_STATES 0x0010
#define APP_SYSTEM_MENU_KEYS 0x0020
#define APP_SYSTEM_MENU_KEY_CHOICE 0x0040
#define APP_SYSTEM_MENU_KEY_ENDS 0x0080
#define APP_SYSTEM_MENU_KEY_MOVE 0x0100
#define APP_SYSTEM_MENU_KEY_SIZE 0x0200
#define APP_SYSTEM_MENU_POPUP_CHAR 0x0400
#define APP_SYSTEM_MENU_OWN_POPUP 0x0800

/* The dialog mnemonics program (gui.dialog_keys). */
#define APP_GUI_DIALOG_KEYS_CHECK 0x0001
#define APP_GUI_DIALOG_KEYS_RADIO 0x0002
#define APP_GUI_DIALOG_KEYS_LABEL 0x0004
#define APP_GUI_DIALOG_KEYS_DISABLED 0x0008
#define APP_GUI_DIALOG_KEYS_PUSH 0x0010
#define APP_GUI_DIALOG_KEYS_GROUP 0x0020
#define APP_GUI_DIALOG_KEYS_ENTER 0x0040

/* gui.gdi_print, one bit per check the GDI32 printing program makes (NP1). */
#define APP_GDI_PRINT_FONT 0x0001
#define APP_GDI_PRINT_CHARSET 0x0002
#define APP_GDI_PRINT_MAPPING 0x0004
#define APP_GDI_PRINT_PRINTER 0x0008
#define APP_GDI_PRINT_STACK_BALANCE 0x0010
#define APP_GDI_PRINT_OBJECTS 0x0020

/* gui.shell, one bit per check the shell program makes (NP1). */
#define APP_SHELL_EXECUTE 0x0001
#define APP_SHELL_ACCEPT 0x0002
#define APP_SHELL_NO_DROP 0x0004
#define APP_SHELL_STACK_BALANCE 0x0008

/* gui.comdlg, one bit per check the common dialogs program makes (NP1). */
#define APP_COMDLG_CANCELLED 0x0001
#define APP_COMDLG_FIND 0x0002
#define APP_COMDLG_TITLE 0x0004
#define APP_COMDLG_STACK_BALANCE 0x0008
#define APP_COMDLG_NO_PRINTER 0x0010
#define APP_COMDLG_TYPE_KEYS 0x0020
#define APP_COMDLG_FONT_FACES 0x0040
#define APP_COMDLG_SAMPLE_FRAMED 0x0080
#define APP_COMDLG_ENDED_BY_HOOK 0x0100
#define APP_COMDLG_HOOK_ENDS 0x0200
#define APP_COMDLG_SECOND_NUL 0x0400

/* gui.memo, one bit per check the memo program makes (NP2). */
#define APP_MEMO_TEXT 0x0001
#define APP_MEMO_LINES 0x0002
#define APP_MEMO_SELECTION 0x0004
#define APP_MEMO_TYPING 0x0008
#define APP_MEMO_FLAGS 0x0010
#define APP_MEMO_FONT_RECT 0x0020
#define APP_MEMO_FORMAT_LINES 0x0040
#define APP_MEMO_BARS 0x0080
#define APP_MEMO_MANY 0x0100
#define APP_MEMO_ROOM 0x0200
#define APP_MEMO_COPY 0x0400
#define APP_MEMO_ALIGN 0x0800
#define APP_MEMO_TOLD 0x1000
#define APP_MEMO_SHORT 0x2000

/* gui.memo_keys, one bit per part the memo keys program works through (NP2). */
#define APP_MEMO_KEYS_TYPE 0x0001
#define APP_MEMO_KEYS_DELETE 0x0002
#define APP_MEMO_KEYS_MOVES 0x0004
#define APP_MEMO_KEYS_WORDS 0x0008
#define APP_MEMO_KEYS_SHIFT 0x0010
#define APP_MEMO_KEYS_PAGES 0x0020
#define APP_MEMO_KEYS_CLIPBOARD 0x0040
#define APP_MEMO_KEYS_UNDO 0x0080
#define APP_MEMO_KEYS_MESSAGES 0x0100
#define APP_MEMO_KEYS_DRAWS 0x0200
#define APP_MEMO_KEYS_SCROLLING 0x0400

/* gui.memo_mouse, one bit per part the memo mouse program works through (NP2). */
#define APP_MEMO_MOUSE_CLICKS 0x0001
#define APP_MEMO_MOUSE_DRAGS 0x0002
#define APP_MEMO_MOUSE_DOUBLE_CLICKS 0x0004
#define APP_MEMO_MOUSE_TIMING 0x0008
#define APP_MEMO_MOUSE_BUTTON 0x0010
#define APP_MEMO_MOUSE_CAPTION 0x0020

/* gui.edit_readonly: what a read-only box takes, of either kind, and EM_SETREADONLY. */
#define APP_EDIT_READONLY_LINE 0x0001
#define APP_EDIT_READONLY_LINES 0x0002
#define APP_EDIT_READONLY_PROGRAM 0x0004
#define APP_EDIT_READONLY_LINE_SET 0x0008
#define APP_EDIT_READONLY_LINES_SET 0x0010
#define APP_EDIT_READONLY_MENU 0x0020
#define APP_EDIT_READONLY_CUT 0x0040

/*
 * The gui.uncover test (TG23): two windows of one process, each of
 * Q09EXPOS's steps held to the messages and paints Windows 95 gave it.
 */
#define APP_GUI_UNCOVER_SHOW_FIRST 0x0001
#define APP_GUI_UNCOVER_SHOW_SECOND 0x0002
#define APP_GUI_UNCOVER_DESTROYED 0x0004
#define APP_GUI_UNCOVER_MOVED_AWAY 0x0008
#define APP_GUI_UNCOVER_MOVED_BACK 0x0010
#define APP_GUI_UNCOVER_HIDDEN 0x0020
#define APP_GUI_UNCOVER_HIDDEN_GONE 0x0040

/*
 * The gui.mouse_event test (TG25): a program works its own mouse with
 * mouse_event and its windows are told what Win32 tells them.
 */
#define APP_GUI_MOUSE_ABSOLUTE 0x0001
#define APP_GUI_MOUSE_RELATIVE 0x0002
#define APP_GUI_MOUSE_PARENTNOTIFY 0x0004
#define APP_GUI_MOUSE_ACTIVATED 0x0008
#define APP_GUI_MOUSE_COMMAND 0x0010
#define APP_GUI_MOUSE_CAPTURED 0x0020
#define APP_GUI_MOUSE_RELEASED_OFF 0x0040
#define APP_GUI_MOUSE_SHIFT 0x0080
#define APP_GUI_MOUSE_THROUGH 0x0100
#define APP_GUI_MOUSE_PRESS_FIRST 0x0200

/*
 * The gui.click_activate test (TG25): two processes' windows, the lower one
 * clicked by the host. The lower one reports ACTIVATED, APP_BACK, PRESSED,
 * REPAINTED and STACKED (on top); the upper one LEFT_APP, DEACTIVATED and
 * STACKED (not on top).
 */
#define APP_GUI_CLICK_ACTIVATED 0x0001
#define APP_GUI_CLICK_APP_BACK 0x0002
#define APP_GUI_CLICK_PRESSED 0x0004
#define APP_GUI_CLICK_REPAINTED 0x0008
#define APP_GUI_CLICK_STACKED 0x0010
#define APP_GUI_CLICK_LEFT_APP 0x0020
#define APP_GUI_CLICK_DEACTIVATED 0x0040

/*
 * The gui.mvp2 tests (TG23): two processes' windows overlapping. Both roles
 * report CLASS and PAINTED. The upper window reports FOUND_OTHER,
 * POSTED_OTHER, OTHER_KEPT, ON_TOP and INVALIDATED_OTHER; the lower one
 * REPAINTED, POSTS_ARRIVED and ACTIVATION.
 */
#define APP_GUI_OVERLAP_CLASS 0x0001
#define APP_GUI_OVERLAP_PAINTED 0x0002
#define APP_GUI_OVERLAP_FOUND_OTHER 0x0004
#define APP_GUI_OVERLAP_POSTED_OTHER 0x0008
#define APP_GUI_OVERLAP_OTHER_KEPT 0x0010
#define APP_GUI_OVERLAP_ON_TOP 0x0020
#define APP_GUI_OVERLAP_REPAINTED 0x0040
#define APP_GUI_OVERLAP_POSTS_ARRIVED 0x0080
#define APP_GUI_OVERLAP_ACTIVATION 0x0100
#define APP_GUI_OVERLAP_INVALIDATED_OTHER 0x0200

/*
 * The gui.controls test: the first process reports LEFT_UP, its dialog shown
 * as it ended; the second BITS, LISTS, TEMPLATE, SB_CTL, COMBO, FOCUS, ICON,
 * GRIP, DISABLED, INITIAL_FOCUS, CARRY, KEEP and MANY.
 */
#define APP_GUI_CONTROLS_LEFT_UP 0x0001
#define APP_GUI_CONTROLS_BITS 0x0001
#define APP_GUI_CONTROLS_LISTS 0x0002
#define APP_GUI_CONTROLS_TEMPLATE 0x0004
#define APP_GUI_CONTROLS_SB_CTL 0x0008
#define APP_GUI_CONTROLS_COMBO 0x0010
#define APP_GUI_CONTROLS_FOCUS 0x0020
#define APP_GUI_CONTROLS_ICON 0x0040
#define APP_GUI_CONTROLS_GRIP 0x0080
#define APP_GUI_CONTROLS_DISABLED 0x0100
#define APP_GUI_CONTROLS_INITIAL_FOCUS 0x0200
#define APP_GUI_CONTROLS_CARRY 0x0400
#define APP_GUI_CONTROLS_KEEP 0x0800
#define APP_GUI_CONTROLS_MANY 0x1000
#define APP_GUI_CONTROLS_ICON_NAMED 0x2000
#define APP_GUI_CONTROLS_PAGE_FOCUS 0x4000
#define APP_GUI_CONTROLS_LABEL_ROW 0x8000

/*
 * The gui.bitmaps test (F1): memory DCs, bitmaps drawn into and blitted, DIB
 * sections, DIBs, pattern and hatch brushes, a palette, and the selection
 * and deletion rules, with the stack balanced across every call.
 */
#define APP_GUI_BITMAPS_MEMORY_DC 0x0001
#define APP_GUI_BITMAPS_CREATE 0x0002
#define APP_GUI_BITMAPS_DRAW 0x0004
#define APP_GUI_BITMAPS_BLIT 0x0008
#define APP_GUI_BITMAPS_SECTION 0x0010
#define APP_GUI_BITMAPS_DIBS 0x0020
#define APP_GUI_BITMAPS_BRUSHES 0x0040
#define APP_GUI_BITMAPS_PALETTE 0x0080
#define APP_GUI_BITMAPS_LIMITS 0x0100
#define APP_GUI_BITMAPS_STACK_BALANCE 0x0200
#define APP_GUI_BITMAPS_CORE 0x0400
#define APP_GUI_BITMAPS_DIB_PARTS 0x0800
#define APP_GUI_BITMAPS_FROM_ITSELF 0x1000
#define APP_GUI_BITMAPS_PART_OF_BITS 0x2000
#define APP_GUI_BITMAPS_TABLES 0x4000
#define APP_GUI_BITMAPS_SMALL_BOX 0x8000

/*
 * The gui.regions test (F3): region objects made, read back, combined,
 * tested, moved and deleted as Windows 95 does them (Q36RGN), a region far
 * past a few rectangles, and the stack balanced across every call.
 */
#define APP_GUI_REGIONS_CREATE 0x0001
#define APP_GUI_REGIONS_DATA 0x0002
#define APP_GUI_REGIONS_COMBINE 0x0004
#define APP_GUI_REGIONS_TESTS 0x0008
#define APP_GUI_REGIONS_LARGE 0x0010
#define APP_GUI_REGIONS_OBJECTS 0x0020
#define APP_GUI_REGIONS_STACK_BALANCE 0x0040

/*
 * The gui.dc_state test (F3): SaveDC's levels and what RestoreDC brings back,
 * MM_TEXT's two origins, and SetROP2's mixes (Q36RGN savedc, origin), with
 * the stack balanced across every call.
 */
#define APP_GUI_DC_STATE_LEVELS 0x0001
#define APP_GUI_DC_STATE_ORIGINS 0x0002
#define APP_GUI_DC_STATE_MIXES 0x0004
#define APP_GUI_DC_STATE_STACK_BALANCE 0x0008

/*
 * The gui.clip test (F3): clip regions selected, copied, cut, moved, tested
 * and taken away as Windows 95 does (Q36RGN clip, savedc), an ellipse drawn
 * through, a window DC under another window, with the stack balanced.
 */
#define APP_GUI_CLIP_NONE 0x0001
#define APP_GUI_CLIP_SELECT 0x0002
#define APP_GUI_CLIP_CUT 0x0004
#define APP_GUI_CLIP_NULL 0x0008
#define APP_GUI_CLIP_DEVICE 0x0010
#define APP_GUI_CLIP_ELLIPSE 0x0020
#define APP_GUI_CLIP_WINDOW 0x0040
#define APP_GUI_CLIP_STACK_BALANCE 0x0080

/*
 * The gui.owed_meanwhile test: what a window comes to owe while it is being
 * told to draw is owed still after it, one bit a way of telling it.
 */
#define APP_GUI_OWED_PAINT 0x0001
#define APP_GUI_OWED_APART 0x0002
#define APP_GUI_OWED_SHOW 0x0004
#define APP_GUI_OWED_FRAME 0x0008
#define APP_GUI_OWED_SIZE 0x0010
#define APP_GUI_OWED_UNCOVERED 0x0020
#define APP_GUI_OWED_ACTIVATED 0x0040
#define APP_GUI_OWED_ASKED 0x0080
#define APP_GUI_OWED_BEHIND 0x0100
#define APP_GUI_OWED_NO_DC 0x0200
#define APP_GUI_OWED_GONE 0x0400

/* The gui.early_erase test: a window erased before its paint comes, one bit a rule. */
#define APP_GUI_EARLY_REFUSED 0x0001
#define APP_GUI_EARLY_UNASKED 0x0002
#define APP_GUI_EARLY_INSIDE 0x0004
#define APP_GUI_EARLY_MENU 0x0008
#define APP_GUI_EARLY_BEHIND 0x0010
#define APP_GUI_EARLY_FLAT 0x0020

/*
 * The gui.update test (F3): update regions owed, validated and read back
 * as Windows 95 does (Q36RGN update), the paint clipped to them, the erase
 * too, RedrawWindow with a region and ScrollWindowEx's region.
 */
#define APP_GUI_UPDATE_TWO 0x0001
#define APP_GUI_UPDATE_VALID 0x0002
#define APP_GUI_UPDATE_ELLIPSE 0x0004
#define APP_GUI_UPDATE_PAINT 0x0008
#define APP_GUI_UPDATE_ERASE 0x0010
#define APP_GUI_UPDATE_REDRAW 0x0020
#define APP_GUI_UPDATE_SCROLL 0x0040
#define APP_GUI_UPDATE_STACK_BALANCE 0x0080
#define APP_GUI_UPDATE_CHILDREN 0x0100
#define APP_GUI_UPDATE_COVERED 0x0200
#define APP_GUI_UPDATE_VALIDATED 0x0400

/* gui.gamegdi, one bit per check the games' drawing program makes (G1). */
#define APP_GUI_GAMEGDI_INFORMATION 0x0001
#define APP_GUI_GAMEGDI_ORIGINS 0x0002
#define APP_GUI_GAMEGDI_FLASH 0x0004
#define APP_GUI_GAMEGDI_DDA 0x0008
#define APP_GUI_GAMEGDI_STACK_BALANCE 0x0010
#define APP_GUI_GAMEGDI_BITMAPS 0x0020

/*
 * The gui.fonts test (F2): fonts made, measured, mapped, drawn, aligned,
 * enumerated, deleted and stocked as Windows 95 does them (Q35FONT), with the
 * stack balanced across every call.
 */
#define APP_GUI_FONTS_CREATE 0x0001
#define APP_GUI_FONTS_METRICS 0x0002
#define APP_GUI_FONTS_EXTENTS 0x0004
#define APP_GUI_FONTS_MAPPING 0x0008
#define APP_GUI_FONTS_DRAW 0x0010
#define APP_GUI_FONTS_ALIGN 0x0020
#define APP_GUI_FONTS_EXT_TEXT 0x0040
#define APP_GUI_FONTS_ENUM 0x0080
#define APP_GUI_FONTS_DELETE 0x0100
#define APP_GUI_FONTS_STOCK 0x0200
#define APP_GUI_FONTS_STACK_BALANCE 0x0400
#define APP_GUI_FONTS_TABS 0x0800
#define APP_GUI_FONTS_ENUM_FONTS 0x1000

/*
 * The gui.icons test (F4): icons and cursors loaded, made, copied, described,
 * destroyed, given to classes and drawn as Windows 95 does them (Q37ICON),
 * with the stack balanced across every call.
 */
#define APP_GUI_ICONS_SYSTEM 0x0001
#define APP_GUI_ICONS_CREATE 0x0002
#define APP_GUI_ICONS_COPY 0x0004
#define APP_GUI_ICONS_LOAD 0x0008
#define APP_GUI_ICONS_DESTROY 0x0010
#define APP_GUI_ICONS_CLASS 0x0020
#define APP_GUI_ICONS_DRAW 0x0040
#define APP_GUI_ICONS_STACK_BALANCE 0x0080

/* gui.keyboard, one bit per check the keyboard program makes (C1, Q43USER's answers). */
#define APP_GUI_KEYBOARD_HELD 0x0001
#define APP_GUI_KEYBOARD_RELEASED 0x0002
#define APP_GUI_KEYBOARD_SET 0x0004
#define APP_GUI_KEYBOARD_LAYOUT 0x0008
#define APP_GUI_KEYBOARD_MAP 0x0010
#define APP_GUI_KEYBOARD_NAMES 0x0020
#define APP_GUI_KEYBOARD_UNWRITABLE 0x0040
#define APP_GUI_KEYBOARD_STACK_BALANCE 0x0080

/* gui.notify, one bit per check the notice and popup program makes (C1, Q43USER's answers). */
#define APP_GUI_NOTIFY_OWN 0x0001
#define APP_GUI_NOTIFY_OTHER 0x0002
#define APP_GUI_NOTIFY_NOT_A_WINDOW 0x0004
#define APP_GUI_NOTIFY_LAST_ERROR 0x0008
#define APP_GUI_NOTIFY_TRACK_CHOSEN 0x0010
#define APP_GUI_NOTIFY_TRACK_CANCELLED 0x0020
#define APP_GUI_NOTIFY_TRACK_RETURNED 0x0040
#define APP_GUI_NOTIFY_STACK_BALANCE 0x0080

/* gui.drawtextex, one bit per check the DrawTextExA program makes (C1, Q43USER's answers). */
#define APP_GUI_DRAWTEXTEX_CALC 0x0001
#define APP_GUI_DRAWTEXTEX_DRAW 0x0002
#define APP_GUI_DRAWTEXTEX_PLAIN 0x0004
#define APP_GUI_DRAWTEXTEX_UNREADABLE 0x0008
#define APP_GUI_DRAWTEXTEX_STACK_BALANCE 0x0010

/* gui.hooks, one bit per check the message filter program makes (C1, Q43USER's answers). */
#define APP_GUI_HOOKS_MEASURED 0x0001
#define APP_GUI_HOOKS_CHAIN 0x0002
#define APP_GUI_HOOKS_CHAIN_END 0x0004
#define APP_GUI_HOOKS_SYSTEM_FIRST 0x0008
#define APP_GUI_HOOKS_REFUSED 0x0010
#define APP_GUI_HOOKS_STACK_BALANCE 0x0020

/* gui.hooks_cbt, one bit per check the WH_CBT program makes (ADR-248). */
#define APP_GUI_CBT_CREATE_FIRST 0x0001
#define APP_GUI_CBT_CREATE_STRUCT 0x0002
#define APP_GUI_CBT_DESTROY 0x0004
#define APP_GUI_CBT_SUBCLASS 0x0008
#define APP_GUI_CBT_CREATE_REFUSED 0x0010
#define APP_GUI_CBT_DESTROY_REFUSED 0x0020
#define APP_GUI_CBT_CHAIN 0x0040
#define APP_GUI_CBT_EVERY_THREAD 0x0080
#define APP_GUI_CBT_STACK_BALANCE 0x0100
#define APP_GUI_CBT_ACTIVATE 0x0200
#define APP_GUI_CBT_FOCUS 0x0400
#define APP_GUI_CBT_MINMAX 0x0800
#define APP_GUI_CBT_SYSCOMMAND 0x1000
#define APP_GUI_CBT_MOVESIZE 0x2000
#define APP_GUI_CBT_CAPTION 0x4000
#define APP_GUI_CBT_BOX 0x8000

/* gui.user_text, one bit per check the program of MFC's text and table calls makes. */
#define APP_GUI_UTEXT_LOWER_BUFF 0x0001
#define APP_GUI_UTEXT_OEM_TO_CHAR 0x0002
#define APP_GUI_UTEXT_TABBED_EXTENT 0x0004
#define APP_GUI_UTEXT_COPY_TABLE 0x0008
#define APP_GUI_UTEXT_STACK_BALANCE 0x0010
#define APP_GUI_UTEXT_CREATE_TABLE 0x0020

/* gui.user_queue, one bit per check the program of MFC's queue and DDE calls makes. */
#define APP_GUI_UQUEUE_POST_THREAD 0x0001
#define APP_GUI_UQUEUE_WAIT_MESSAGE 0x0002
#define APP_GUI_UQUEUE_SET_QUEUE 0x0004
#define APP_GUI_UQUEUE_DDE_REUSE 0x0008
#define APP_GUI_UQUEUE_STACK_BALANCE 0x0010

/* gui.user_windows, one bit per check the program of MFC's window and pointer calls makes. */
#define APP_GUI_UWIN_OWNED_POPUPS 0x0001
#define APP_GUI_UWIN_CLIP_CURSOR 0x0002
#define APP_GUI_UWIN_STACK_BALANCE 0x0004

/* gui.palette, one bit per check the program of made palettes makes (ADR-250). */
#define APP_GUI_PAL_CREATE 0x0001
#define APP_GUI_PAL_SET 0x0002
#define APP_GUI_PAL_RESIZE 0x0004
#define APP_GUI_PAL_NEAREST 0x0008
#define APP_GUI_PAL_INDEX_COLOR 0x0010
#define APP_GUI_PAL_STACK_BALANCE 0x0020
#define APP_GUI_PAL_ANIMATE 0x0040

/* gui.palette_tools, one bit per check the program of PALETTEINDEX's pens and brushes makes. */
#define APP_PALETTE_TOOLS_FILLS 0x0001
#define APP_PALETTE_TOOLS_LINES 0x0002
#define APP_PALETTE_TOOLS_MAKERS 0x0004
#define APP_PALETTE_TOOLS_AS_SET 0x0008
#define APP_PALETTE_TOOLS_PAST_END 0x0010
#define APP_PALETTE_TOOLS_DESCRIBED 0x0020
#define APP_PALETTE_TOOLS_ERASED 0x0040
#define APP_PALETTE_TOOLS_STATICS 0x0080
#define APP_PALETTE_TOOLS_EDITS 0x0100
#define APP_PALETTE_TOOLS_LISTS 0x0200
#define APP_PALETTE_TOOLS_BAR 0x0400
#define APP_PALETTE_TOOLS_BY_DEFAULT 0x0800

/* gui.gdi_paint, one bit per check the program of Paint's GDI calls makes (ADR-250). */
#define APP_GUI_GDIP_STACK_BALANCE 0x0001
#define APP_GUI_GDIP_DIBITMAP 0x0002
#define APP_GUI_GDIP_DIBITMAP_MONO 0x0004
#define APP_GUI_GDIP_POLYLINE 0x0008
#define APP_GUI_GDIP_POLYLINE_TO 0x0010
#define APP_GUI_GDIP_POLYLINE_MANY 0x0020
#define APP_GUI_GDIP_FILL_MODE 0x0040
#define APP_GUI_GDIP_WINDING 0x0080
#define APP_GUI_GDIP_POLYGON_REGION 0x0100
#define APP_GUI_GDIP_EXT_CLIP 0x0200
#define APP_GUI_GDIP_ROUND_RECT 0x0400
#define APP_GUI_GDIP_BEZIER 0x0800
#define APP_GUI_GDIP_BEZIER_TO 0x1000
#define APP_GUI_GDIP_FLOOD_SURFACE 0x2000
#define APP_GUI_GDIP_FLOOD_BORDER 0x4000
#define APP_GUI_GDIP_IN_PLACE 0x8000

/* gui.gdi_state, one bit per check the program of Paint's GDI state calls makes (ADR-250). */
#define APP_GUI_GDIS_STACK_BALANCE 0x0001
#define APP_GUI_GDIS_EXT_PEN 0x0002
#define APP_GUI_GDIS_ARC_DIRECTION 0x0004
#define APP_GUI_GDIS_STUBS 0x0008
#define APP_GUI_GDIS_CLIP_PATH 0x0010
#define APP_GUI_GDIS_MAPPING 0x0020
#define APP_GUI_GDIS_CHAR_EXTRA 0x0040
#define APP_GUI_GDIS_JUSTIFICATION 0x0080
#define APP_GUI_GDIS_MAPPER_ESCAPE 0x0100
#define APP_GUI_GDIS_ENUM_FONTS 0x0200
#define APP_GUI_GDIS_FILL_SECTION 0x0400
#define APP_GUI_GDIS_DISPLAY_DC 0x0800
#define APP_GUI_GDIS_DIB_INTO_MONO 0x1000
#define APP_GUI_GDIS_FILL_AROUND 0x2000
#define APP_GUI_GDIS_FILL_COMB 0x4000
#define APP_GUI_GDIS_MONO_RULES 0x8000

/* gui.section and gui.section_cost, one bit per check the DIB section program makes (ADR-253). */
#define APP_GUI_SECTION_STACK_BALANCE 0x0001
#define APP_GUI_SECTION_WHITE 0x0002
#define APP_GUI_SECTION_LINES 0x0004
#define APP_GUI_SECTION_SET 0x0008
#define APP_GUI_SECTION_SEEN 0x0010
#define APP_GUI_SECTION_SWEEP 0x0020
#define APP_GUI_SECTION_LOOP 0x0040
#define APP_GUI_SECTION_AFTER_DRAW 0x0080
#define APP_GUI_SECTION_PROTECT 0x0100
#define APP_GUI_SECTION_GRAY 0x0200
#define APP_GUI_SECTION_TABLE0 0x0400
#define APP_GUI_SECTION_TABLE_CHANGE 0x0800
#define APP_GUI_SECTION_OWN_COLOURS 0x1000

/* gui.items_across, one bit per check the program driving another's dialog makes (ADR-202). */
#define APP_GUI_ITEMS_TEXT 0x0001
#define APP_GUI_ITEMS_CHECK 0x0002
#define APP_GUI_ITEMS_SEND 0x0004
#define APP_GUI_ITEMS_TITLE 0x0008
#define APP_GUI_ITEMS_CLOSED 0x0010
#define APP_GUI_ITEMS_INT 0x0020

/* gui.wallpaper, one bit per check the program setting the desktop's wallpaper makes (ADR-254). */
#define APP_GUI_WALL_TILED 0x0001
#define APP_GUI_WALL_TOLD 0x0002
#define APP_GUI_WALL_KEPT 0x0004
#define APP_GUI_WALL_CENTRED 0x0008
#define APP_GUI_WALL_MISSING 0x0010
#define APP_GUI_WALL_REMOVED 0x0020
#define APP_GUI_WALL_PAINTED 0x0040
#define APP_GUI_WALL_CLIPPED 0x0080
#define APP_GUI_WALL_QUIET 0x0100
#define APP_GUI_WALL_INI 0x0200
#define APP_GUI_WALL_ABSENT_TILES 0x0400

/* gui.metafile, one bit per check the program of metafiles in memory makes (ADR-250). */
#define APP_GUI_META_STACK_BALANCE 0x0001
#define APP_GUI_META_RECORDED 0x0002
#define APP_GUI_META_CLOSED 0x0004
#define APP_GUI_META_ENUMERATED 0x0008
#define APP_GUI_META_STOPPED 0x0010
#define APP_GUI_META_PLAYED 0x0020
#define APP_GUI_META_COPIED 0x0040
#define APP_GUI_META_RECORD 0x0080
#define APP_GUI_META_DROPPED 0x0100
#define APP_GUI_META_COLOURS 0x0200

/* gui.gray, one bit per check the GrayStringA program makes (C1, Q43USER's answers). */
#define APP_GUI_GRAY_MEASURED 0x0001
#define APP_GUI_GRAY_BRUSH 0x0002
#define APP_GUI_GRAY_ANSWER 0x0004
#define APP_GUI_GRAY_STACK_BALANCE 0x0008

/* gui.hide_rules, one bit per rule of showing and hiding the program checks (C1, Q43USER). */
#define APP_GUI_HIDE_STATIC_ERASE 0x0001
#define APP_GUI_HIDE_FLAGS 0x0002
#define APP_GUI_HIDE_SIZE_ONCE 0x0004

/* gui.arc, one bit per check the Arc, Polygon and SetObjectOwner program makes (C1). */
#define APP_GUI_ARC_UPPER_HALF 0x0001
#define APP_GUI_ARC_POLYGON_REFUSED 0x0002
#define APP_GUI_ARC_OWNER 0x0004

/* gui.wordpad_user, one bit per check the program of RICHED32's and WordPad's USER32 calls makes.
 */
#define APP_GUI_WORDPAD_USER_OEM 0x0001
#define APP_GUI_WORDPAD_USER_EXTRA 0x0002
#define APP_GUI_WORDPAD_USER_UNREGISTER 0x0004
#define APP_GUI_WORDPAD_USER_WORDS 0x0008
#define APP_GUI_WORDPAD_USER_SCROLL 0x0010
#define APP_GUI_WORDPAD_USER_LAYOUTS 0x0020

/* gui.clip_viewer, one bit per check the clipboard viewer chain program makes. */
#define APP_GUI_CLIP_VIEWER_JOINED 0x0001
#define APP_GUI_CLIP_VIEWER_CHANGED 0x0002
#define APP_GUI_CLIP_VIEWER_LEFT 0x0004

/* gui.wordpad_gdi, one bit per check the program of RICHED32's GDI32 calls makes. */
#define APP_GUI_WORDPAD_GDI_INVERT 0x0001
#define APP_GUI_WORDPAD_GDI_BITS 0x0002
#define APP_GUI_WORDPAD_GDI_MEASURES 0x0004
#define APP_GUI_WORDPAD_GDI_CHARSETS 0x0008
#define APP_GUI_WORDPAD_GDI_UPDATE 0x0010
#define APP_GUI_WORDPAD_GDI_ORDERED 0x0020

/* gui.edit_select, one bit per check the edit selected by keys makes. */
#define APP_GUI_EDIT_SELECT_END 0x0001
#define APP_GUI_EDIT_SELECT_LEFT 0x0002
#define APP_GUI_EDIT_SELECT_RIGHT 0x0004
#define APP_GUI_EDIT_SELECT_HOME 0x0008
#define APP_GUI_EDIT_SELECT_REPLACE 0x0010
#define APP_GUI_EDIT_SELECT_WORD 0x0020
#define APP_GUI_EDIT_SELECT_FROM_END 0x0040
#define APP_GUI_EDIT_SELECT_FROM_START 0x0080
#define APP_GUI_EDIT_SELECT_AT_THE_EDGES 0x0100
#define APP_GUI_EDIT_SELECT_UP_DOWN 0x0200
#define APP_GUI_EDIT_SELECT_UP_DOWN_SHIFT 0x0400
#define APP_GUI_EDIT_SELECT_BY_PROGRAM 0x0800

/* gui.edit_scroll, one bit per check the program of boxes that scroll sideways makes. */
#define APP_GUI_EDIT_SCROLL_PASTE 0x0001
#define APP_GUI_EDIT_SCROLL_CLICK 0x0002
#define APP_GUI_EDIT_SCROLL_ASKED 0x0004
#define APP_GUI_EDIT_SCROLL_HIGHLIGHT 0x0008
#define APP_GUI_EDIT_SCROLL_UNDO 0x0010
#define APP_GUI_EDIT_SCROLL_STAYS 0x0020
#define APP_GUI_EDIT_SCROLL_LIMIT 0x0040
#define APP_GUI_EDIT_SCROLL_WORD 0x0080
#define APP_GUI_EDIT_SCROLL_SETSEL 0x0100
#define APP_GUI_EDIT_SCROLL_KEY 0x0200
#define APP_GUI_EDIT_SCROLL_WHOLE 0x0400
#define APP_GUI_EDIT_SCROLL_LONGER 0x0800

/* gui.combo_simple, one bit per check of a simple combo box given other sizes. */
#define APP_GUI_COMBO_SIMPLE_MADE 0x0001
#define APP_GUI_COMBO_SIMPLE_TALLER 0x0002
#define APP_GUI_COMBO_SIMPLE_SHORTER 0x0004
#define APP_GUI_COMBO_SIMPLE_WIDER 0x0008
#define APP_GUI_COMBO_SIMPLE_NOT_CUT 0x0010

/* gui.scrollbar_brush, one bit per answer to a scroll bar that asks for its brush. */
#define APP_GUI_SCROLLBAR_BRUSH_NONE 0x0001
#define APP_GUI_SCROLLBAR_BRUSH_NUMBER 0x0002
#define APP_GUI_SCROLLBAR_BRUSH_WHITE 0x0004
#define APP_GUI_SCROLLBAR_BRUSH_HIGHLIGHT 0x0008
#define APP_GUI_SCROLLBAR_BRUSH_DERIVED 0x0010

/* gui.made_text, one bit per check of where controls put text made bold or slanted. */
#define APP_GUI_MADE_TEXT_PUSH 0x0001
#define APP_GUI_MADE_TEXT_LINES 0x0002
#define APP_GUI_MADE_TEXT_GRAYED 0x0004
#define APP_GUI_MADE_TEXT_CHECK 0x0008
#define APP_GUI_MADE_TEXT_GROUP 0x0010
#define APP_GUI_MADE_TEXT_STATIC 0x0020
#define APP_GUI_MADE_TEXT_MEASURED 0x0040

/* gui.list_many, one bit per check the program with long lists makes. */
#define APP_GUI_LIST_MANY_ADDED 0x0001
#define APP_GUI_LIST_MANY_TEXT 0x0002
#define APP_GUI_LIST_MANY_SELECTED 0x0004
#define APP_GUI_LIST_MANY_COMBO 0x0008
#define APP_GUI_LIST_MANY_EMPTIED 0x0010

/* gui.listbox_tabs, one bit per check the tabbed list boxes program makes. */
#define APP_GUI_LISTBOX_TABS_DEFAULT 0x0001
#define APP_GUI_LISTBOX_TABS_SET 0x0002
#define APP_GUI_LISTBOX_TABS_PAST 0x0004
#define APP_GUI_LISTBOX_TABS_PLAIN 0x0008

/* gui.combo_owner, one bit per check the owner-drawn combo boxes program makes. */
#define APP_GUI_COMBO_OWNER_LIST_FIELD 0x0001
#define APP_GUI_COMBO_OWNER_EDIT_FIELD 0x0002
#define APP_GUI_COMBO_OWNER_ROWS 0x0004
#define APP_GUI_COMBO_OWNER_TEXT 0x0008

/* gui.metafile_text, one bit per check the program of text on metafile DCs makes (ADR-257). */
#define APP_GUI_META_TEXT_RECORDS 0x0001
#define APP_GUI_META_TEXT_SLOTS 0x0002
#define APP_GUI_META_TEXT_PLAYED 0x0004
#define APP_GUI_META_TEXT_ENUMERATED 0x0008

/* gui.loop_filters, one bit per loop the filter program saw call its filter (C1, PROVISIONAL). */
#define APP_GUI_LOOPS_MENU 0x0001
#define APP_GUI_LOOPS_MESSAGE_BOX 0x0002
#define APP_GUI_LOOPS_MOVE 0x0004
#define APP_GUI_LOOPS_DIALOG 0x0008
#define APP_GUI_LOOPS_UNHOOKED 0x0010

/* gui.box_init: a message box told WM_INITDIALOG hidden, its owner disabled (SHOTSPA PA10). */
#define APP_GUI_BOX_INIT_TOLD 0x0001
#define APP_GUI_BOX_INIT_OWNER 0x0002
#define APP_GUI_BOX_INIT_CENTRED 0x0004
#define APP_GUI_BOX_INIT_ANSWERED 0x0008
#define APP_GUI_BOX_INIT_COLOR_SHOWN 0x0010
#define APP_GUI_BOX_INIT_OPEN_SHOWN 0x0020
#define APP_GUI_BOX_INIT_FONT_HIDDEN 0x0040
#define APP_GUI_BOX_INIT_COLOR_OPENED 0x0080

/*
 * gui.dialog_focus: a dialog showing itself inside WM_INITDIALOG and answering
 * TRUE, or FALSE (run 12's Q100CFND dm1, dl1 and dl2).
 */
#define APP_GUI_DIALOG_FOCUS_QUIET 0x0001
#define APP_GUI_DIALOG_FOCUS_FIRST 0x0002
#define APP_GUI_DIALOG_FOCUS_ASKED 0x0004
#define APP_GUI_DIALOG_FOCUS_TOLD 0x0008
#define APP_GUI_DIALOG_FOCUS_MODELESS 0x0010
#define APP_GUI_DIALOG_FOCUS_PASSED 0x0020

/* gui.child_order: a child put at the bottom of its siblings (run 12's WordPad shots). */
#define APP_GUI_CHILD_ORDER_MADE 0x0001
#define APP_GUI_CHILD_ORDER_LOWERED 0x0002
#define APP_GUI_CHILD_ORDER_SHOWN 0x0004

/* gui.caption_icon: the caption's icon after WM_SETICON (run 12's WordPad shots). */
#define APP_GUI_CAPTION_ICON_CLASS 0x0001
#define APP_GUI_CAPTION_ICON_BIG 0x0002
#define APP_GUI_CAPTION_ICON_ASKED 0x0004
#define APP_GUI_CAPTION_ICON_SMALL 0x0008
#define APP_GUI_CAPTION_ICON_BESIDE 0x0010
#define APP_GUI_CAPTION_ICON_MODAL 0x0020
#define APP_GUI_CAPTION_ICON_MODAL_GIVEN 0x0040
#define APP_GUI_CAPTION_ICON_MODAL_TAKEN 0x0080
#define APP_GUI_CAPTION_ICON_MODAL_CLASS 0x0100

/* gui.system_colors: SetSysColors, its messages and what is drawn after it (Q124USR). */
#define APP_SYSTEM_COLORS_SET 0x0001
#define APP_SYSTEM_COLORS_TOLD 0x0002
#define APP_SYSTEM_COLORS_DRAWN 0x0004
#define APP_SYSTEM_COLORS_SAME 0x0008
#define APP_SYSTEM_COLORS_PAST 0x0010
#define APP_SYSTEM_COLORS_UNREAD 0x0020
#define APP_SYSTEM_COLORS_KEPT 0x0040
#define APP_SYSTEM_COLORS_STACK_BALANCE 0x0080

/* gui.draw_caption: DrawCaptionTempA, a task button's face or a caption drawn in a DC. */
#define APP_DRAW_CAPTION_BUTTON 0x0001
#define APP_DRAW_CAPTION_PUSHED 0x0002
#define APP_DRAW_CAPTION_PARTS 0x0004
#define APP_DRAW_CAPTION_BARE 0x0008
#define APP_DRAW_CAPTION_CUT 0x0010
#define APP_DRAW_CAPTION_GIVEN 0x0020
#define APP_DRAW_CAPTION_DC 0x0040
#define APP_DRAW_CAPTION_OWN 0x0080
#define APP_DRAW_CAPTION_TITLE 0x0100
#define APP_DRAW_CAPTION_CENTERED 0x0200
#define APP_DRAW_CAPTION_NOTHING 0x0400
#define APP_DRAW_CAPTION_NARROW 0x0800

/* gui.simple_static: an SS_SIMPLE static with no text paints nothing (run 12's PA34). */
#define APP_GUI_SIMPLE_STATIC_EMPTY 0x0001
#define APP_GUI_SIMPLE_STATIC_LABELLED 0x0002

/* gui.control_messages, one bit per check the common-control program makes (C2, Q48CCA). */
#define APP_GUI_CTLMSG_FORMAT_QUERY 0x0001
#define APP_GUI_CTLMSG_FORMAT_OTHER 0x0002
#define APP_GUI_CTLMSG_STACK_BALANCE 0x0004
#define APP_GUI_CTLMSG_STYLE_IN_CREATE 0x0008
#define APP_GUI_CTLMSG_STYLE_WINDOW 0x0010
#define APP_GUI_CTLMSG_STYLE_REWRITTEN 0x0020
#define APP_GUI_CTLMSG_OTHER_LONGS 0x0040
#define APP_GUI_CTLMSG_PROP_ATOMS 0x0080
#define APP_GUI_CTLMSG_PROP_REFERENCES 0x0100
#define APP_GUI_CTLMSG_NCCREATE_FRAME 0x0200
#define APP_GUI_CTLMSG_CREATE_MOVE 0x0400
#define APP_GUI_CTLMSG_DESTROY_HIDDEN 0x0800
#define APP_GUI_CTLMSG_CHILD_ACTIVATE 0x1000
#define APP_GUI_CTLMSG_STATIC_EDGE 0x2000
#define APP_GUI_CTLMSG_CORNER_ROUTED 0x4000
#define APP_GUI_CTLMSG_DESTROY_MOVES 0x8000

/* gui.clip_paint, one bit per check the clipping-parent paint program makes (C2, Q48CCA). */
#define APP_GUI_CLIP_MOVED 0x0001
#define APP_GUI_CLIP_GROWN 0x0002
#define APP_GUI_CLIP_SHRUNK 0x0004
#define APP_GUI_CLIP_NEVER_PAINTED 0x0008
#define APP_GUI_CLIP_UNCOVERED 0x0010
#define APP_GUI_CLIP_OWED_UNDER 0x0020
#define APP_GUI_CLIP_SIBLING 0x0040
#define APP_GUI_CLIP_ORDER 0x0080
#define APP_GUI_CLIP_SHOWN 0x0100
#define APP_GUI_CLIP_SHOWN_INACTIVE 0x0200
#define APP_GUI_CLIP_MOVED_KEPT 0x0400
#define APP_GUI_CLIP_NOT_COPIED 0x0800
#define APP_GUI_CLIP_NOT_REDRAWN 0x1000
#define APP_GUI_CLIP_OWED_AGAIN 0x2000
#define APP_GUI_CLIP_HIDDEN 0x4000
#define APP_GUI_CLIP_WAITS 0x8000

/* gui.clip_carry, one bit per thing that goes along with a child a clipping parent has placed. */
#define APP_CLIP_CARRY_CHILDREN 0x0001
#define APP_CLIP_CARRY_OWED 0x0002
#define APP_CLIP_CARRY_TAKEN 0x0004
#define APP_CLIP_CARRY_KEPT_BITS 0x0008
#define APP_CLIP_CARRY_ACROSS 0x0010
#define APP_CLIP_CARRY_FOCUS 0x0020

/* user.char_class, one bit per rule of IsCharLowerA and IsCharAlphaNumericA. */
#define APP_CHAR_CLASS_LOWER 0x0001
#define APP_CHAR_CLASS_ALPHANUMERIC 0x0002
#define APP_CHAR_CLASS_ALL 0x0004
#define APP_CHAR_CLASS_LOW_BYTE 0x0008
#define APP_CHAR_CLASS_STACK_BALANCE 0x0010

/* gui.fatal_box, one bit per thing FatalAppExitA does to the program that calls it. */
#define APP_GUI_FATAL_BOX 0x0001
#define APP_GUI_FATAL_CLOSED 0x0002
#define APP_GUI_FATAL_QUIET 0x0004
#define APP_GUI_FATAL_NOT_ASKED 0x0008

/* gui.pages: a page moved where its non-clipping sheet still owes a paint, as MFC 3.0 moves one. */
#define APP_GUI_PAGES_CONTROL 0x0001
#define APP_GUI_PAGES_FACE 0x0002

/* gui.mono_brush: solid brushes laid on a monochrome bitmap as Windows 95 dithers them (PA35). */
#define APP_GUI_MONO_BRUSH_LEVELS 0x0001
#define APP_GUI_MONO_BRUSH_FILL_RECT 0x0002
#define APP_GUI_MONO_BRUSH_PATBLT 0x0004
#define APP_GUI_MONO_BRUSH_SHAPE 0x0008

/* gui.resize_children: a non-clipping window sized with its corner kept, and its child. */
#define APP_GUI_RESIZE_CHILDREN_OWN 0x0001
#define APP_GUI_RESIZE_CHILDREN_OTHER 0x0002

/* gui.peek_input: the input PeekMessageA sees and leaves. */
#define APP_GUI_PEEK_PRESS 0x0001
#define APP_GUI_PEEK_TAKEN 0x0002
#define APP_GUI_PEEK_DOUBLE 0x0004
#define APP_GUI_PEEK_FRAME 0x0008
#define APP_GUI_PEEK_AGAIN 0x0010
#define APP_GUI_PEEK_DISABLED 0x0020
#define APP_GUI_PEEK_KEY 0x0040
#define APP_GUI_PEEK_SWITCH 0x0080
#define APP_GUI_PEEK_FILTER 0x0100
#define APP_GUI_PEEK_WAIT 0x0200

/* gui.wheel: who hears the mouse's wheel, and how (ADR-634). */
#define APP_GUI_WHEEL_FOCUS 0x0001
#define APP_GUI_WHEEL_CAPTURED 0x0002
#define APP_GUI_WHEEL_KEYS 0x0004
#define APP_GUI_WHEEL_JOINED 0x0008
#define APP_GUI_WHEEL_PARENT 0x0010
#define APP_GUI_WHEEL_POPUP 0x0020
#define APP_GUI_WHEEL_NO_FOCUS 0x0040
#define APP_GUI_WHEEL_MENU 0x0080
#define APP_GUI_WHEEL_MOVE 0x0100
#define APP_GUI_WHEEL_WAIT 0x0200
#define APP_GUI_WHEEL_STILL 0x0400
#define APP_GUI_WHEEL_CALL 0x0800
#define APP_GUI_WHEEL_PRESENT 0x1000

/* gui.wheel_lines: how many lines a notch of the wheel scrolls (ADR-634). */
#define APP_GUI_WHEEL_LINES_START 0x0001
#define APP_GUI_WHEEL_LINES_SET 0x0002
#define APP_GUI_WHEEL_LINES_KEPT 0x0004
#define APP_GUI_WHEEL_LINES_TOLD 0x0008

/* gui.wheel_controls: what the system's own controls do with the wheel (ADR-634). */
#define APP_GUI_WHEEL_CONTROLS_MEMO 0x0001
#define APP_GUI_WHEEL_CONTROLS_PARTS 0x0002
#define APP_GUI_WHEEL_CONTROLS_LINES 0x0004
#define APP_GUI_WHEEL_CONTROLS_SHIFT 0x0008
#define APP_GUI_WHEEL_CONTROLS_ACROSS 0x0010
#define APP_GUI_WHEEL_CONTROLS_BARE 0x0020
#define APP_GUI_WHEEL_CONTROLS_SINGLE 0x0040
#define APP_GUI_WHEEL_CONTROLS_LIST 0x0080
#define APP_GUI_WHEEL_CONTROLS_LIST_BARE 0x0100
#define APP_GUI_WHEEL_CONTROLS_COLUMNS 0x0200
#define APP_GUI_WHEEL_CONTROLS_WIDE 0x0400
#define APP_GUI_WHEEL_CONTROLS_COMBO 0x0800
#define APP_GUI_WHEEL_CONTROLS_COMBO_EDIT 0x1000
#define APP_GUI_WHEEL_CONTROLS_COMBO_LIST 0x2000
#define APP_GUI_WHEEL_CONTROLS_TREE 0x4000

/* gui.menu_timers, one bit per check the menu-loop timers program makes (C2, Q48CCA). */
#define APP_GUI_MENU_TIMERS_INSIDE 0x0001
#define APP_GUI_MENU_TIMERS_IDLE 0x0002
#define APP_GUI_MENU_TIMERS_STACK_BALANCE 0x0004
#define APP_GUI_MENU_TIMERS_IDLE_PAINT 0x0008

/* gui.menu_waits, one bit per thing a program does while its menu is open. */
#define APP_GUI_MENU_WAITS_POSTED 0x0001
#define APP_GUI_MENU_WAITS_DRAWN_UNDER 0x0002
#define APP_GUI_MENU_WAITS_MARK_KEPT 0x0004
#define APP_GUI_MENU_WAITS_SECOND_PRESS 0x0008
#define APP_GUI_MENU_WAITS_FILTERED 0x0010
#define APP_GUI_MENU_WAITS_MARK_GONE 0x0020
#define APP_GUI_MENU_WAITS_DESKTOP 0x0040

/* gui.menu_buttons, one bit per thing a button does in an open menu. */
#define APP_GUI_MENU_BUTTONS_AWAY 0x0001
#define APP_GUI_MENU_BUTTONS_DRAGGED 0x0002
#define APP_GUI_MENU_BUTTONS_GRAYED 0x0004
#define APP_GUI_MENU_BUTTONS_DEFAULT 0x0008
#define APP_GUI_MENU_BUTTONS_POPUP 0x0010
#define APP_GUI_MENU_BUTTONS_ICON_AGAIN 0x0020
#define APP_GUI_MENU_BUTTONS_ICON_TWICE 0x0040

/* gui.icon_menu: the system menus of an MDI client's children. */
#define APP_GUI_ICON_MENU_WORDS 0x0001
#define APP_GUI_ICON_MENU_PICTURE 0x0002
#define APP_GUI_ICON_MENU_PLACE 0x0004
#define APP_GUI_ICON_MENU_TWICE 0x0008
#define APP_GUI_ICON_MENU_AGAIN 0x0010
#define APP_GUI_ICON_MENU_CLOSED 0x0020

/* gui.file_box, one bit per check the program that opens file boxes on its own files makes. */
#define APP_GUI_FILE_BOX_PATTERN 0x0001
#define APP_GUI_FILE_BOX_FOLDER 0x0002
#define APP_GUI_FILE_BOX_EXTENSION 0x0004
#define APP_GUI_FILE_BOX_ICONS 0x0008
#define APP_GUI_FILE_BOX_NEW 0x0010
#define APP_GUI_FILE_BOX_OLD_SAVE 0x0020

/* gui.mdi, one bit per check the program with an MDI client makes. */
#define APP_GUI_MDI_MADE 0x0001
#define APP_GUI_MDI_LIST 0x0002
#define APP_GUI_MDI_KEYS 0x0004
#define APP_GUI_MDI_MAXIMIZED 0x0008
#define APP_GUI_MDI_PLACED 0x0010
#define APP_GUI_MDI_BARS 0x0020
#define APP_GUI_MDI_MORE 0x0040
#define APP_GUI_MDI_CLOSED 0x0080
#define APP_GUI_MDI_STACK_BALANCE 0x0100

/* gui.mdi_rules, one bit per rule of an MDI client the recorded programs do not meet. */
#define APP_GUI_MDI_RULES_BARS 0x0001
#define APP_GUI_MDI_RULES_SCROLLED 0x0002
#define APP_GUI_MDI_RULES_ICONS 0x0004
#define APP_GUI_MDI_RULES_LISTED 0x0008
#define APP_GUI_MDI_RULES_BAR 0x0010
#define APP_GUI_MDI_RULES_ACTIVATED 0x0020
#define APP_GUI_MDI_RULES_TURNS 0x0040
#define APP_GUI_MDI_RULES_LAST 0x0080
#define APP_GUI_MDI_RULES_MADE 0x0100
#define APP_GUI_MDI_RULES_MAXIMIZED 0x0200
#define APP_GUI_MDI_RULES_ASKED 0x0400
#define APP_GUI_MDI_RULES_COMMANDS 0x0800
#define APP_GUI_MDI_RULES_KEYS 0x1000
#define APP_GUI_MDI_RULES_ARRANGED 0x2000
#define APP_GUI_MDI_RULES_RAISED 0x4000
#define APP_GUI_MDI_RULES_STACK_BALANCE 0x8000

/* user.menuex, one bit per check the extended-menu program makes (Q82MEX). */
#define APP_USER_MENUEX_LOADS 0x0001
#define APP_USER_MENUEX_ITEMS 0x0002
#define APP_USER_MENUEX_CUT 0x0004
#define APP_USER_MENUEX_BY_COMMAND 0x0008
#define APP_USER_MENUEX_REFUSED 0x0010
#define APP_USER_MENUEX_HELP_IDS 0x0020
#define APP_USER_MENUEX_INSERT 0x0040
#define APP_USER_MENUEX_SET 0x0080
#define APP_USER_MENUEX_DEFAULT 0x0100
#define APP_USER_MENUEX_RADIO 0x0200
#define APP_USER_MENUEX_MARKS 0x0400

/* user.menu_levels, one bit per check the menu windows program makes (Q82MENU lv2). */
#define APP_USER_MENU_LEVELS_SYSTEM 0x0001
#define APP_USER_MENU_LEVELS_BAR 0x0002
#define APP_USER_MENU_LEVELS_BACK 0x0004
#define APP_USER_MENU_LEVELS_ALONE 0x0008
#define APP_USER_MENU_LEVELS_GONE 0x0010
#define APP_USER_MENU_LEVELS_RECTS 0x0020

/* user.menu_cascade, one bit per check the menu levels program makes (Q82MENU). */
#define APP_USER_MENU_CASCADE_KEYS_OPEN 0x0001
#define APP_USER_MENU_CASCADE_KEYS_BACK 0x0002
#define APP_USER_MENU_CASCADE_KEYS_CHOOSE 0x0004
#define APP_USER_MENU_CASCADE_MOUSE_OPEN 0x0008
#define APP_USER_MENU_CASCADE_MOUSE_CHOOSE 0x0010
#define APP_USER_MENU_CASCADE_HOVER 0x0020
#define APP_USER_MENU_CASCADE_PARAMS 0x0040
#define APP_USER_MENU_CASCADE_KEYED_HOVER 0x0080

/* user.menu_crossing, one bit per check the program crossing a menu's items makes (Q96HOVX). */
#define APP_USER_MENU_CROSSING_REST 0x0001
#define APP_USER_MENU_CROSSING_ENTER 0x0002
#define APP_USER_MENU_CROSSING_BACK 0x0004
#define APP_USER_MENU_CROSSING_KEY 0x0008
#define APP_USER_MENU_CROSSING_PRESS 0x0010
#define APP_USER_MENU_CROSSING_CLICK 0x0020
#define APP_USER_MENU_CROSSING_EDGE 0x0040

/* user.menu_paint, one bit per check the program with an owner-drawn menu open makes. */
#define APP_USER_MENU_PAINT_WAITING 0x0001
#define APP_USER_MENU_PAINT_EDGE 0x0002
#define APP_USER_MENU_PAINT_UNCOVERED 0x0004
#define APP_USER_MENU_PAINT_OTHER_THREAD 0x0008
#define APP_USER_MENU_PAINT_BESIDE 0x0010

/* user.menu_sends, one bit per check the sends-inside-loops program makes (run 9, part C). */
#define APP_USER_MENU_SENDS_MENU 0x0001
#define APP_USER_MENU_SENDS_MOVE 0x0002

/* k32.selectors, one bit per check the 16:16 pointer program makes (C2, ADR-165). */
#define APP_SELECTORS_MAP 0x0001
#define APP_SELECTORS_MAP_IN_FRAME 0x0002
#define APP_SELECTORS_UNMAP 0x0004
#define APP_SELECTORS_UNMAP_ARRAY 0x0008
#define APP_SELECTORS_NO_LOCK 0x0010

/* k32.thunks, one bit per check the flat-thunk program makes (C2, ADR-165). */
#define APP_THUNKS_ATTACH 0x0001
#define APP_THUNKS_REFUSED 0x0002
#define APP_THUNKS_REASONS 0x0004
#define APP_THUNKS_MAP_FIX 0x0008
#define APP_THUNKS_STACK_BALANCE 0x0010
#define APP_THUNKS_STUBS 0x0020

/* k32.ordinals, one bit per check the program importing KERNEL32 by ordinal makes (C2). */
#define APP_K32ORD_BOUND 0x0001
#define APP_K32ORD_CALLED 0x0002
#define APP_K32ORD_STACK_BALANCE 0x0004

/* shell.unnamed, one bit per check the program importing SHELL32's unnamed functions makes. */
#define APP_UNNAMED_BOUND 0x0001
#define APP_UNNAMED_NO_FONT 0x0002
#define APP_UNNAMED_PATH 0x0004
#define APP_UNNAMED_HOOK 0x0008
#define APP_UNNAMED_SHFREE 0x0010
#define APP_UNNAMED_STACK_BALANCE 0x0020

/* shell.run_box, one bit per check the program opening SHELL32's Run box makes. */
#define APP_RUN_BOX_SHAPE 0x0001
#define APP_RUN_BOX_ENABLE 0x0002
#define APP_RUN_BOX_CANCEL 0x0004
#define APP_RUN_BOX_RUN 0x0008
#define APP_RUN_BOX_OFFERED 0x0010
#define APP_RUN_BOX_FLAGS 0x0020
#define APP_RUN_BOX_STACK_BALANCE 0x0040
#define APP_RUN_BOX_AGAIN 0x0080
#define APP_RUN_BOX_MISSING 0x0100

/* gui.taskman, one bit per check the program running TASKMAN beside its windows makes. */
#define APP_TASKMAN_STARTED 0x0001
#define APP_TASKMAN_LISTED 0x0002
#define APP_TASKMAN_CASCADED 0x0004
#define APP_TASKMAN_MINIMIZED 0x0008
#define APP_TASKMAN_SWITCHED 0x0010
#define APP_TASKMAN_BOXES 0x0020
#define APP_TASKMAN_KEPT 0x0040

/* gui.regedit, one bit per check the program working Windows 95's REGEDIT makes. */
#define APP_REGEDIT_STARTED 0x0001
#define APP_REGEDIT_OPENED 0x0002
#define APP_REGEDIT_MADE 0x0004
#define APP_REGEDIT_MODIFIED 0x0008
#define APP_REGEDIT_EXPORTED 0x0010
#define APP_REGEDIT_IMPORTED 0x0020
#define APP_REGEDIT_CONNECT 0x0040
#define APP_REGEDIT_PRINT 0x0080
#define APP_REGEDIT_CLOSED 0x0100

/* gui.cut_brush, one bit per check the program handing back its brush cut to a word makes. */
#define APP_CUT_BRUSH_NAMED 0x0001
#define APP_CUT_BRUSH_DRAWN 0x0002
#define APP_CUT_BRUSH_GONE 0x0004

/* gui.animated_rects, one bit per check the program animating Q80SHL's rectangles makes. */
#define APP_ANIMATED_AT_ONCE 0x0001
#define APP_ANIMATED_CAPTION 0x0002
#define APP_ANIMATED_REFUSED 0x0004
#define APP_ANIMATED_STACK_BALANCE 0x0008

/* shell.exit_box, one bit per check the program opening SHELL32's Shut Down box makes. */
#define APP_EXIT_BOX_FAKE_DESKTOP 0x0001
#define APP_EXIT_BOX_SHAPE 0x0002
#define APP_EXIT_BOX_DIMMED 0x0004
#define APP_EXIT_BOX_NESTED 0x0008
#define APP_EXIT_BOX_CANCEL 0x0010
#define APP_EXIT_BOX_STACK_BALANCE 0x0020
#define APP_EXIT_BOX_CHOICE 0x0040

/* user.end_session, one bit per check the program whose window refuses ExitWindowsEx makes. */
#define APP_END_SESSION_REFUSED 0x0001
#define APP_END_SESSION_TOLD 0x0002
#define APP_END_SESSION_SHUT_DOWN 0x0004
#define APP_END_SESSION_GOES_ON 0x0008
#define APP_END_SESSION_STACK_BALANCE 0x0010
#define APP_END_SESSION_ASKER_ENDED 0x0020

/* gui.arrange, one bit per check the program arranging Q80SHL's windows makes. */
#define APP_ARRANGE_CASCADE 0x0001
#define APP_ARRANGE_CASCADE_RECT 0x0002
#define APP_ARRANGE_TILE 0x0004
#define APP_ARRANGE_TILE_SKIP 0x0008
#define APP_ARRANGE_WINDOWS 0x0010
#define APP_ARRANGE_KIDS 0x0020
#define APP_ARRANGE_KIDS_CASCADE 0x0040
#define APP_ARRANGE_WINDOWS_KIDS 0x0080
#define APP_ARRANGE_ICONIC 0x0100
#define APP_ARRANGE_STACK_BALANCE 0x0200
#define APP_ARRANGE_POPUP 0x0400
#define APP_ARRANGE_BARRED 0x0800

/* gui.close_window, one bit per check the CloseWindow program makes (Q80SHL close). */
#define APP_CLOSE_SHOWN_ELSEWHERE 0x0001
#define APP_CLOSE_ACTIVE 0x0002
#define APP_CLOSE_TOLD 0x0004
#define APP_CLOSE_MINIMIZED 0x0008
#define APP_CLOSE_INACTIVE 0x0010
#define APP_CLOSE_CHILD 0x0020
#define APP_CLOSE_ELSEWHERE 0x0040
#define APP_CLOSE_BOXLESS 0x0080
#define APP_CLOSE_RESTORED_ELSEWHERE 0x0100
#define APP_CLOSE_MAXIMIZED 0x0200
#define APP_CLOSE_DEAD 0x0400
#define APP_CLOSE_STACK_BALANCE 0x0800

/* gui.activation, one bit per case of Q83ACT's the activation program replays (ADR-215). */
#define APP_GUI_ACTIVATION_DESTROY 0x0001
#define APP_GUI_ACTIVATION_HIDE 0x0002
#define APP_GUI_ACTIVATION_MINIMIZE 0x0004
#define APP_GUI_ACTIVATION_DISABLE 0x0008
#define APP_GUI_ACTIVATION_BOTTOM 0x0010
#define APP_GUI_ACTIVATION_LAST 0x0020
#define APP_GUI_ACTIVATION_FALLBACK 0x0040
#define APP_GUI_ACTIVATION_OWNER 0x0080
#define APP_GUI_ACTIVATION_OWNED 0x0100
#define APP_GUI_ACTIVATION_DESKTOP 0x0200
#define APP_GUI_ACTIVATION_DRAWN_AFTER 0x0400
#define APP_GUI_ACTIVATION_CAPTION 0x0800
#define APP_GUI_ACTIVATION_BOUNCED 0x1000
#define APP_GUI_ACTIVATION_CLOSE_KEY 0x2000

/* gui.shell_hook, one bit per check of what a shell hears (ADR-216). */
#define APP_SHELL_HOOK_ANSWERS 0x0001
#define APP_SHELL_HOOK_QUIET 0x0002
#define APP_SHELL_HOOK_TOLD 0x0004
#define APP_SHELL_HOOK_SILENT 0x0008
#define APP_SHELL_HOOK_FORGOTTEN 0x0010
#define APP_SHELL_HOOK_UNDER 0x0020
#define APP_SHELL_HOOK_OWNERS 0x0040
#define APP_SHELL_HOOK_ICON 0x0080

/* gui.desktop_files: the desktop folder's files on SHELL.EXE's desktop (ADR-220). */
#define APP_DESKTOP_FILES_LISTED 0x0001
#define APP_DESKTOP_FILES_RENAMED 0x0002
#define APP_DESKTOP_FILES_NEW 0x0004
#define APP_DESKTOP_FILES_DELETED 0x0008
#define APP_DESKTOP_FILES_ARRANGE 0x0010
#define APP_DESKTOP_FILES_SPECIAL 0x0020

/* user.copydata, one bit per check of WM_COPYDATA between processes (ADR-217). */
#define APP_COPYDATA_READ 0x0001
#define APP_COPYDATA_ANSWERED 0x0002

/*
 * user.w95stubs, one bit per check the wide-call program makes over USER32's
 * calls Windows 95 exports only as failing stubs (win32-gaps).
 */
#define APP_U32STUBS_ANSWERS 0x0001
#define APP_U32STUBS_ERRORS 0x0002
#define APP_U32STUBS_UNWRITTEN 0x0004
#define APP_U32STUBS_STACK_BALANCE 0x0008

/* gui.palette_use, one bit per check the palette-use program makes (win32-gaps). */
#define APP_PALUSE_ANSWERS 0x0001
#define APP_PALUSE_ERROR_KEPT 0x0002
#define APP_PALUSE_STACK_BALANCE 0x0004

/* gui.icon_files, one bit per check the icon-file program makes (win32-gaps). */
#define APP_ICONFILE_WRITTEN 0x0001
#define APP_ICONFILE_CURSOR 0x0002
#define APP_ICONFILE_ICON 0x0004
#define APP_ICONFILE_REFUSED 0x0008
#define APP_ICONFILE_DESTROYED 0x0010
#define APP_ICONFILE_STACK_BALANCE 0x0020
#define APP_ICONFILE_BITMAP 0x0040

/* gui.cursor_gone, one bit per check the cursor-gone program makes (win32-gaps). */
#define APP_CURSORGONE_MADE 0x0001
#define APP_CURSORGONE_CLEAN 0x0002
#define APP_CURSORGONE_CARET 0x0004

/* gui.exclusive_screen, one bit per check the exclusive-screen program makes (ADR-415). */
#define APP_EXCL_TAKEN 0x0001
#define APP_EXCL_MODE 0x0002
#define APP_EXCL_BUFFERS 0x0004
#define APP_EXCL_SHOWN 0x0008
#define APP_EXCL_FLIP 0x0010
#define APP_EXCL_LOST 0x0020
#define APP_EXCL_RESTORED 0x0040
#define APP_EXCL_DESKTOP 0x0080
#define APP_EXCL_MEMORY 0x0100
#define APP_EXCL_BOX_KEPT 0x0200
#define APP_EXCL_WINDOWS_KEPT 0x0400
#define APP_EXCL_NESTED 0x0800

/* gui.exclusive_index and its recolouring: a 256-colour exclusive screen. */
#define APP_EXCLIDX_REFUSED 0x0001
#define APP_EXCLIDX_MODE 0x0002
#define APP_EXCLIDX_BUFFERS 0x0004
#define APP_EXCLIDX_SHOWN 0x0008
#define APP_EXCLIDX_BACK 0x0010
#define APP_EXCLIDX_CAPS 0x0020
#define APP_EXCLIDX_ASKED 0x0040
#define APP_EXCLIDX_CHILD 0x0080

/* gui.exclusive_end: the exclusive-end program took the screen and set its mode (ADR-415). */
#define APP_EXCLEND_SET 0x0001
#define APP_EXCLEND_CRASH_BACK 0x0002
#define APP_EXCLEND_FOREIGN 0x0004
#define APP_EXCLEND_NOT_OWNER 0x0008

/* gui.suspend_send, one bit per check the suspend-send program makes (win32-gaps' holds). */
#define APP_SUSPENDSEND_HELD 0x0001
#define APP_SUSPENDSEND_DELIVERED 0x0002
#define APP_SUSPENDSEND_ENDED 0x0004

/* gui.carry_strings: texts sent to another process's lists, edit and windows (ADR-287). */
#define APP_CARRY_LIST 0x0001
#define APP_CARRY_DATA 0x0002
#define APP_CARRY_COMBO 0x0004
#define APP_CARRY_EDIT 0x0008
#define APP_CARRY_SECTION 0x0010
#define APP_CARRY_ANSWERS 0x0020
#define APP_CARRY_LONG 0x0040
#define APP_CARRY_GAVE_UP 0x0080

/* user.window_text: window texts as long as Windows 95 keeps them (ADR-284, Q102WTXT). */
#define APP_WINDOW_TEXT_STATIC 0x0001
#define APP_WINDOW_TEXT_BUTTON 0x0002
#define APP_WINDOW_TEXT_TOP 0x0004
#define APP_WINDOW_TEXT_LOW_WORD 0x0008
#define APP_WINDOW_TEXT_STORE 0x0010
#define APP_WINDOW_TEXT_EDIT 0x0020
#define APP_WINDOW_TEXT_MULTILINE 0x0040
#define APP_WINDOW_TEXT_EDIT_LONG 0x0080

/* user.dialog_long_text: a template's long texts, past the creation's payload too (ADR-284). */
#define APP_DIALOG_LONG_TEXTS 0x0001
#define APP_DIALOG_LONG_PAST_PAYLOAD 0x0002
#define APP_DIALOG_LONG_HOOKED 0x0004
#define APP_DIALOG_LONG_BLOCK_FREED 0x0008

/* gui.text_long: GDI's text calls past 256 bytes (ADR-285). */
#define APP_TEXT_LONG_EXTENT 0x0001
#define APP_TEXT_LONG_DRAWN 0x0002
#define APP_TEXT_LONG_DX 0x0004
#define APP_TEXT_LONG_TABBED 0x0008
#define APP_TEXT_LONG_BREAK_BLANK 0x0010

/* gui.views_scroll: a folder's list past 64 items, rows first, scrolled (ADR-219). */
#define APP_VIEWS_SCROLL_MANY 0x0001
#define APP_VIEWS_SCROLL_ROWS 0x0002
#define APP_VIEWS_SCROLL_BAR 0x0004
#define APP_VIEWS_SCROLL_VISIBLE 0x0008
#define APP_VIEWS_SCROLL_DESKTOP 0x0010

/* gui.views_header: SysHeader32's columns, clicks and dividers (ADR-219). */
#define APP_VIEWS_HEADER_LAYOUT 0x0001
#define APP_VIEWS_HEADER_ITEMS 0x0002
#define APP_VIEWS_HEADER_CLICK 0x0004
#define APP_VIEWS_HEADER_DRAG 0x0008
#define APP_VIEWS_HEADER_FIT 0x0010

/* gui.views_details: the details view over its header (ADR-219). */
#define APP_VIEWS_DETAILS_ROWS 0x0001
#define APP_VIEWS_DETAILS_WIDTH 0x0002
#define APP_VIEWS_DETAILS_CLICK 0x0004
#define APP_VIEWS_DETAILS_FIT 0x0008
#define APP_VIEWS_DETAILS_SORT 0x0010
#define APP_VIEWS_DETAILS_BAND 0x0020
#define APP_VIEWS_DETAILS_OVERHANG 0x0040

/* gui.views_label: a label's edit, Enter and Esc (ADR-219). */
#define APP_VIEWS_LABEL_BEGIN 0x0001
#define APP_VIEWS_LABEL_WRAP 0x0002
#define APP_VIEWS_LABEL_ENTER 0x0004
#define APP_VIEWS_LABEL_ESCAPE 0x0008
#define APP_VIEWS_LABEL_AGAIN 0x0010
#define APP_VIEWS_LABEL_KEPT 0x0020
#define APP_VIEWS_LABEL_EMPTIED 0x0040

/* gui.views_select: Ctrl+click, the rubber band and type-ahead (ADR-219). */
#define APP_VIEWS_SELECT_CONTROL 0x0001
#define APP_VIEWS_SELECT_BAND 0x0002
#define APP_VIEWS_SELECT_TYPED 0x0004
#define APP_VIEWS_SELECT_AGAIN 0x0008
#define APP_VIEWS_SELECT_RIGHT 0x0010

/* gui.views_threads: lists on several threads at once (ADR-219, folders2). */
#define APP_VIEWS_THREADS_LISTS 0x0001

/* gui.views_status: msctls_statusbar32's place, parts, texts and simple mode (ADR-219). */
#define APP_VIEWS_STATUS_PLACED 0x0001
#define APP_VIEWS_STATUS_PARTS 0x0002
#define APP_VIEWS_STATUS_TEXTS 0x0004
#define APP_VIEWS_STATUS_SIMPLE 0x0008

/* gui.views_status_sized: a window's corner dragged, its status bar drawn for the new size. */
#define APP_VIEWS_STATUS_WIDER 0x0001
#define APP_VIEWS_STATUS_NARROWER 0x0002
#define APP_VIEWS_STATUS_TALLER 0x0004

/* gui.views_cursor: the arrow again off a window's edge, and a header's divider. */
#define APP_VIEWS_CURSOR_LIST 0x0001
#define APP_VIEWS_CURSOR_TABS 0x0002
#define APP_VIEWS_CURSOR_HEADER 0x0004
#define APP_VIEWS_CURSOR_DIVIDER 0x0008

/* gui.views_toolbar: ToolbarWindow32's layout, states, clicks and tips (ADR-219). */
#define APP_VIEWS_TOOLBAR_LAID 0x0001
#define APP_VIEWS_TOOLBAR_STATES 0x0002
#define APP_VIEWS_TOOLBAR_CLICK 0x0004
#define APP_VIEWS_TOOLBAR_TIP 0x0008
#define APP_VIEWS_TOOLBAR_DIVIDER 0x0010
#define APP_VIEWS_TOOLBAR_OWNED 0x0020

/* gui.views_across: the list's horizontal bar, its change notices and selected count (ADR-219). */
#define APP_VIEWS_ACROSS_DETAILS 0x0001
#define APP_VIEWS_ACROSS_LIST 0x0002
#define APP_VIEWS_ACROSS_CHANGED 0x0004

/* gui.views_wheel: how far the wheel takes each of the list's views (ADR-634). */
#define APP_VIEWS_WHEEL_ICONS 0x0001
#define APP_VIEWS_WHEEL_PAGE 0x0002
#define APP_VIEWS_WHEEL_DETAILS 0x0004
#define APP_VIEWS_WHEEL_LIST 0x0008
#define APP_VIEWS_WHEEL_LEFT 0x0010

/* The gui.views_tabs test: the task band's buttons' width. */
#define APP_VIEWS_TABS_WIDTH 0x0001

/* gui.views_arrange: places given, Line up, a new cell, Arrange, Auto Arrange, a sort (ADR-219). */
#define APP_VIEWS_ARRANGE_PLACED 0x0001
#define APP_VIEWS_ARRANGE_LINED 0x0002
#define APP_VIEWS_ARRANGE_NEW 0x0004
#define APP_VIEWS_ARRANGE_GRID 0x0008
#define APP_VIEWS_ARRANGE_AUTO 0x0010
#define APP_VIEWS_ARRANGE_SORTED 0x0020

/* gui.views_modes: small icons and list, by style (ADR-219). */
#define APP_VIEWS_MODES_SMALL 0x0001
#define APP_VIEWS_MODES_LIST 0x0002
#define APP_VIEWS_MODES_BACK 0x0004
#define APP_VIEWS_MODES_ACROSS 0x0008

/* gui.dde_carry, one bit per check of DDE between processes (ADR-208). */
#define APP_DDE_CARRY_EXECUTED 0x0001
#define APP_DDE_CARRY_ACKED 0x0002
#define APP_DDE_CARRY_REQUESTED 0x0004
#define APP_DDE_CARRY_LONG 0x0008
#define APP_DDE_CARRY_FREED 0x0010
#define APP_DDE_CARRY_TWICE 0x0020

/* gui.metafile_play, one bit per kind of record played. */
#define APP_GUI_METAFILE_PLAY_LINES 0x0001
#define APP_GUI_METAFILE_PLAY_SHAPES 0x0002
#define APP_GUI_METAFILE_PLAY_POLYGONS 0x0004
#define APP_GUI_METAFILE_PLAY_MOVED 0x0008
#define APP_GUI_METAFILE_PLAY_PICTURES 0x0010
#define APP_GUI_METAFILE_PLAY_FLOODS 0x0020
#define APP_GUI_METAFILE_PLAY_OBJECTS 0x0040

/* gui.dde_pair, one bit per check of DDEML at both ends, in two processes (ADR-813). */
#define APP_DDE_PAIR_REGISTERED 0x0001
#define APP_DDE_PAIR_CONNECTED 0x0002
#define APP_DDE_PAIR_CONFIRMED 0x0004
#define APP_DDE_PAIR_REQUESTED 0x0008
#define APP_DDE_PAIR_POKED 0x0010
#define APP_DDE_PAIR_EXECUTED 0x0020
#define APP_DDE_PAIR_TOLD 0x0040
#define APP_DDE_PAIR_ONE_AT_A_TIME 0x0080
#define APP_DDE_PAIR_TOLD_SILENTLY 0x0100
#define APP_DDE_PAIR_SEVERAL 0x0200
#define APP_DDE_PAIR_ENDED 0x0400
#define APP_DDE_PAIR_NO_ATOM 0x0800

/* gui.tray_protocol, one bit per check of Shell_NotifyIconA and SHAppBarMessage (ADR-217). */
#define APP_TRAY_PROTOCOL_ABSENT 0x0001
#define APP_TRAY_PROTOCOL_NOTIFY 0x0002
#define APP_TRAY_PROTOCOL_APPBAR 0x0004
#define APP_TRAY_PROTOCOL_BARE 0x0008
#define APP_TRAY_PROTOCOL_REFUSED 0x0010

/* gui.min_rect, one bit per check of HSHELL_GETMINRECT and the zoom (ADR-216). */
#define APP_MIN_RECT_SENT 0x0001
#define APP_MIN_RECT_RESTORE 0x0002
#define APP_MIN_RECT_ZOOM 0x0004
#define APP_MIN_RECT_SYSCOMMAND 0x0008

/* gui.switch_keys, one bit per check of Alt+Tab, Alt+Esc and Ctrl+Esc (ADR-218). */
#define APP_SWITCH_BOX 0x0001
#define APP_SWITCH_TAB 0x0002
#define APP_SWITCH_BACK 0x0004
#define APP_SWITCH_CANCEL 0x0008
#define APP_SWITCH_ALT_ESCAPE 0x0010
#define APP_SWITCH_CONTROL_ESCAPE 0x0020
#define APP_SWITCH_STEP_BACK 0x0040
#define APP_SWITCH_LOWERED_UNCOVERS 0x0080
#define APP_SWITCH_OPEN_BOX 0x0100
#define APP_SWITCH_HIDDEN_BOX 0x0200
#define APP_SWITCH_OWNER_ICON 0x0400
#define APP_SWITCH_DISABLED 0x0800
#define APP_SWITCH_FROM_UNLISTED 0x1000
#define APP_SWITCH_TOOL_OWNER 0x2000
#define APP_SWITCH_HIDDEN_OWNER 0x4000
#define APP_SWITCH_HIDDEN_ACTIVE 0x8000

/* gui.windows_key and gui.windows_key_exclusive: a Windows key alone, with others and kept. */
#define APP_WINDOWS_KEY_ALONE 0x0001
#define APP_WINDOWS_KEY_HELD 0x0002
#define APP_WINDOWS_KEY_WITH 0x0004
#define APP_WINDOWS_KEY_AFTER 0x0008
#define APP_WINDOWS_KEY_HOT 0x0010
#define APP_WINDOWS_KEY_SWITCHING 0x0020
#define APP_WINDOWS_KEY_EXCLUSIVE 0x0001
#define APP_WINDOWS_KEY_BACK 0x0002

/* gui.input_idle, one bit per check of WaitForInputIdle and VkKeyScanA. */
#define APP_INPUT_IDLE_WAITED 0x0001
#define APP_INPUT_IDLE_BAD_HANDLE 0x0002
#define APP_INPUT_IDLE_KEY_SCAN 0x0004

/* gui.button_picture, one bit per check of a BS_BITMAP push button (ADR-220). */
#define APP_BUTTON_PICTURE_IMAGE 0x0001
#define APP_BUTTON_PICTURE_DRAWN 0x0002
#define APP_BUTTON_PICTURE_PUSHED 0x0004

/* gui.task_menu, one bit per check of 0x0313's system menu. */
#define APP_TASK_MENU_PLACED 0x0001
#define APP_TASK_MENU_DEFAULT 0x0002
#define APP_TASK_MENU_KEYBOARD 0x0004

/* gui.desktop, one bit per check of SHELL.EXE's desktop as SHOTSD read Explorer's (ADR-220). */
#define APP_DESKTOP_PROGMAN 0x0001
#define APP_DESKTOP_VIEW 0x0002
#define APP_DESKTOP_ITEMS 0x0004
#define APP_DESKTOP_STATE 0x0008
#define APP_DESKTOP_MENUS 0x0010

/* user.send_threads, one bit per check the program sending between its threads makes (ADR-202). */
#define APP_SEND_IDLE 0x0001
#define APP_SEND_TIMEOUT_IDLE 0x0002
#define APP_SEND_NULL_RESULT 0x0004
#define APP_SEND_BUSY 0x0008
#define APP_SEND_CROSSED 0x0010
#define APP_SEND_BLOCK 0x0020
#define APP_SEND_ENDED 0x0040
#define APP_SEND_DEAD 0x0080
#define APP_SEND_STACK_BALANCE 0x0100
#define APP_SEND_NESTED 0x0200

/* user.thread_queues, one bit per check the program whose threads end with windows makes (ADR-226).
 */
#define APP_THREAD_QUEUES_IN_TURN 0x0001
#define APP_THREAD_QUEUES_LEFT 0x0002
#define APP_THREAD_QUEUES_UNCOVERED 0x0004
#define APP_THREAD_QUEUES_TOLD 0x0008
#define APP_THREAD_QUEUES_ACTIVE 0x0010

/* user.broadcast, one bit per check of messages to HWND_BROADCAST (W2's Q102BCST). */
#define APP_BROADCAST_SEND_ALL 0x0001
#define APP_BROADCAST_SEND_ORDER 0x0002
#define APP_BROADCAST_SEND_ANSWER 0x0004
#define APP_BROADCAST_OTHER_THREAD 0x0008
#define APP_BROADCAST_POST_OWNED 0x0010
#define APP_BROADCAST_TIMEOUT 0x0020
#define APP_BROADCAST_NOTIFY 0x0040
#define APP_BROADCAST_ALL_ONES 0x0080

/* user.msgwait_send, one bit per check of a send to a thread in MsgWaitForMultipleObjects. */
#define APP_MSGWAIT_SEND_AT_ONCE 0x0001
#define APP_MSGWAIT_SEND_EVENT 0x0002
#define APP_MSGWAIT_HELD 0x0004

/* gui.default_place, one bit per check the CW_USEDEFAULT and MessageBoxA program makes (R11 C1). */
#define APP_DEFAULT_PLACE_PLACES 0x0001
#define APP_DEFAULT_PLACE_BOX 0x0002
#define APP_DEFAULT_PLACE_DIALOG 0x0004

/* gui.own_frame, one bit per check of a frame a window's WM_NCCALCSIZE keeps (ADR-235). */
#define APP_OWN_FRAME_MADE 0x0001
#define APP_OWN_FRAME_CHILD 0x0002
#define APP_OWN_FRAME_MOVED 0x0004
#define APP_OWN_FRAME_PAINTED 0x0008
#define APP_OWN_FRAME_WHOLE 0x0010
#define APP_OWN_FRAME_WHOLE_HIT 0x0020
#define APP_OWN_FRAME_WHOLE_PAINTED 0x0040
#define APP_OWN_FRAME_WHOLE_REFRAMED 0x0080
#define APP_OWN_FRAME_WHOLE_LATER 0x0100
#define APP_OWN_FRAME_WHOLE_OPENED 0x0200
#define APP_OWN_FRAME_PAST 0x0400

/* gui.find_window_ex, one bit per check of FindWindowExA. */
#define APP_FIND_WINDOW_EX_TOP 0x0001
#define APP_FIND_WINDOW_EX_CHILDREN 0x0002
#define APP_FIND_WINDOW_EX_NONE 0x0004

/* gui.shell_folders, one bit per check of what SHELL32 tells a desktop of the program's own
 * (ADR-228). */
#define APP_SHELL_FOLDERS_SENT 0x0001
#define APP_SHELL_FOLDERS_REFUSED 0x0002
#define APP_SHELL_FOLDERS_CHANGE_PATH 0x0004
#define APP_SHELL_FOLDERS_CHANGE_LIST 0x0008
#define APP_SHELL_FOLDERS_BIN 0x0010
#define APP_SHELL_FOLDERS_LISTS 0x0020

/* gui.folder_open, one bit per check of SHELL.EXE's folder windows as they open (ADR-227). */
#define APP_FOLDER_OPEN_ONE 0x0001
#define APP_FOLDER_OPEN_SIZES 0x0002
#define APP_FOLDER_OPEN_SPELLINGS 0x0004
#define APP_FOLDER_OPEN_RESTORED 0x0008
#define APP_FOLDER_OPEN_PARENT 0x0010
#define APP_FOLDER_OPEN_CLOSED 0x0020
#define APP_FOLDER_OPEN_FOCUS 0x0040
#define APP_FOLDER_OPEN_LATER 0x0080

/* gui.folder_views, one bit per check of what SHELL.EXE's folder windows show (ADR-227). */
#define APP_FOLDER_VIEWS_COLUMNS 0x0001
#define APP_FOLDER_VIEWS_TEXTS 0x0002
#define APP_FOLDER_VIEWS_SORTED 0x0004
#define APP_FOLDER_VIEWS_ARRANGED 0x0008
#define APP_FOLDER_VIEWS_MODES 0x0010
#define APP_FOLDER_VIEWS_STATUS 0x0020
#define APP_FOLDER_VIEWS_REFRESH 0x0040
#define APP_FOLDER_VIEWS_DRIVES 0x0080
#define APP_FOLDER_VIEWS_STYLES 0x0100
#define APP_FOLDER_VIEWS_WHEEL 0x0200

/* gui.folder_streams, one bit per check of what SHELL.EXE's folder windows keep (ADR-227). */
#define APP_FOLDER_STREAMS_KEPT 0x0001
#define APP_FOLDER_STREAMS_COLUMNS 0x0002
#define APP_FOLDER_STREAMS_AGAIN 0x0004
#define APP_FOLDER_STREAMS_NEW 0x0008
#define APP_FOLDER_STREAMS_CAP 0x0010
#define APP_FOLDER_STREAMS_BARS_FIRST 0x0020

/* gui.folder_bars, one bit per check of SHELL.EXE's folder windows' bars and menus (ADR-227). */
#define APP_FOLDER_BARS_TOOLBAR 0x0001
#define APP_FOLDER_BARS_VIEWS 0x0002
#define APP_FOLDER_BARS_TIP 0x0004
#define APP_FOLDER_BARS_ADDRESS 0x0008
#define APP_FOLDER_BARS_PICK 0x0010
#define APP_FOLDER_BARS_MENUS 0x0020
#define APP_FOLDER_BARS_HELP 0x0040
#define APP_FOLDER_BARS_KEPT 0x0080
#define APP_FOLDER_BARS_TREE 0x0100
#define APP_FOLDER_BARS_ADDRESS_TIP 0x0200
#define APP_FOLDER_BARS_VERB_HELP 0x0400
#define APP_FOLDER_BARS_ABOUT 0x0800

/* gui.folder_files, one bit per check of changing files in SHELL.EXE's folder windows. */
#define APP_FOLDER_FILES_RENAMED 0x0001
#define APP_FOLDER_FILES_REFUSED 0x0002
#define APP_FOLDER_FILES_NEW 0x0004
#define APP_FOLDER_FILES_DELETED 0x0008
#define APP_FOLDER_FILES_FOR_GOOD 0x0010
#define APP_FOLDER_FILES_SELECT_ALL 0x0020
#define APP_FOLDER_FILES_INVERTED 0x0040
#define APP_FOLDER_FILES_CASE 0x0080
#define APP_FOLDER_FILES_NUMBERED 0x0100
#define APP_FOLDER_FILES_FOCUSED_FIRST 0x0200
#define APP_FOLDER_FILES_FOREGROUND 0x0400
#define APP_FOLDER_FILES_RETYPED 0x0800

/* gui.folder_refresh, one bit per check of the folder windows and desktop keeping current. */
#define APP_FOLDER_REFRESH_NAMES 0x0001
#define APP_FOLDER_REFRESH_KEYED 0x0002
#define APP_FOLDER_REFRESH_NOTIFIED 0x0004
#define APP_FOLDER_REFRESH_FOLDER_GONE 0x0008
#define APP_FOLDER_REFRESH_DESKTOP 0x0010
#define APP_FOLDER_REFRESH_PROMPT 0x0020

/* gui.recycle_window, one bit per check of the Recycle Bin's window and the desktop's bin. */
#define APP_RECYCLE_WINDOW_OPENED 0x0001
#define APP_RECYCLE_WINDOW_LISTED 0x0002
#define APP_RECYCLE_WINDOW_DESKTOP 0x0004
#define APP_RECYCLE_WINDOW_RESTORED 0x0008
#define APP_RECYCLE_WINDOW_DELETED 0x0010
#define APP_RECYCLE_WINDOW_EMPTIED 0x0020
#define APP_RECYCLE_WINDOW_FOLLOWED 0x0040

/* gui.progman, one bit per check of SHELL.EXE's Program Manager DDE (ADR-230). */
#define APP_PROGMAN_CONNECTED 0x0001
#define APP_PROGMAN_GROUP 0x0002
#define APP_PROGMAN_ITEM 0x0004
#define APP_PROGMAN_REQUESTED 0x0008
#define APP_PROGMAN_DELETED 0x0010
#define APP_PROGMAN_QUOTED 0x0020
#define APP_PROGMAN_FOLLOWED 0x0040

/* shell.bin_verbs, one bit per check of the Recycle Bin's private calls (ADR-229). */
#define APP_BIN_VERBS_LIST 0x0001
#define APP_BIN_VERBS_RESTORE 0x0002
#define APP_BIN_VERBS_DELETE 0x0004
#define APP_BIN_VERBS_EMPTY 0x0008
#define APP_BIN_VERBS_KEPT_EMPTY 0x0010
#define APP_BIN_VERBS_REFUSED 0x0020
#define APP_BIN_VERBS_ONE 0x0040
#define APP_BIN_VERBS_REPLACE_BOX 0x0080
#define APP_BIN_VERBS_READ_ONLY 0x0100
#define APP_BIN_VERBS_SPECIAL_BOX 0x0200
#define APP_BIN_VERBS_REPLACE_HELD 0x0400

/* gui.full_screen: the taskbar under a window over the whole screen, and back (SHOTSPA8). */
#define APP_FULL_SCREEN_TOPMOST 0x0001
#define APP_FULL_SCREEN_UNDER 0x0002
#define APP_FULL_SCREEN_BACK 0x0004
#define APP_FULL_SCREEN_MENUED 0x0008
#define APP_FULL_SCREEN_OVER_DESKTOP 0x0010
#define APP_FULL_SCREEN_BUTTON 0x0020
#define APP_FULL_SCREEN_COVERED 0x0040

/* shell.copy_self, one bit per check of SHFileOperationA copying a file onto its own folder. */
#define APP_COPY_SELF_RENAMED 0x0001
#define APP_COPY_SELF_REFUSED 0x0002
#define APP_COPY_SELF_NUMBERED 0x0004

/* shell.app_paths: ShellExecuteA finding a program by App Paths (acrobat-setup). */
#define APP_APPPATHS_EXE 0x0001
#define APP_APPPATHS_BARE 0x0002
#define APP_APPPATHS_PATH 0x0004
#define APP_APPPATHS_GONE 0x0008
#define APP_APPPATHS_DEFAULTS 0x0010

/* shell.link_icon: a shortcut's picture, and SHGFI_LINKOVERLAY's. */
#define APP_SHELL_LINK_ICON_PICTURE 0x0001
#define APP_SHELL_LINK_ICON_FLAG 0x0002
#define APP_SHELL_LINK_ICON_TARGET 0x0004

/*
 * dll.system_ordinals, one bit per check the program importing the other system DLLs by
 * Windows 95's ordinals makes (ADR-164).
 */
#define APP_SYSORD_BOUND 0x0001
#define APP_SYSORD_CALLED 0x0002
#define APP_SYSORD_BY_ORDINAL 0x0004
#define APP_SYSORD_MISSES 0x0008
#define APP_SYSORD_ALIASES 0x0010
#define APP_SYSORD_STACK_BALANCE 0x0020

/* k32.sysmisc, one bit per check the small-calls program makes (C1, Q42SYS's answers). */
#define APP_SYSMISC_INTERLOCKED 0x0001
#define APP_SYSMISC_MOVE 0x0002
#define APP_SYSMISC_THREAD_CALLS 0x0004
#define APP_SYSMISC_LOCALE 0x0008
#define APP_SYSMISC_DBCS 0x0010
#define APP_SYSMISC_STRING_POINTER 0x0020
#define APP_SYSMISC_FILE_SIZE 0x0040
#define APP_SYSMISC_STACK_BALANCE 0x0080
#define APP_SYSMISC_STRING_POINTER_W 0x0100
#define APP_SYSMISC_ZERO 0x0200

/* k32.perfcounter, one bit per check the counter program makes (win32-gaps). */
#define APP_PERFCOUNTER_FREQUENCY 0x0001
#define APP_PERFCOUNTER_MONOTONIC 0x0002
#define APP_PERFCOUNTER_FINE 0x0004
#define APP_PERFCOUNTER_RATE 0x0008
#define APP_PERFCOUNTER_BAD_BUFFER 0x0010
#define APP_PERFCOUNTER_STACK_BALANCE 0x0020

/* k32.system_locales, one bit per check the locale program makes (win32-gaps). */
#define APP_SYSLOCALES_INSTALLED 0x0001
#define APP_SYSLOCALES_SUPPORTED 0x0002
#define APP_SYSLOCALES_STOPPED 0x0004
#define APP_SYSLOCALES_REFUSED 0x0008
#define APP_SYSLOCALES_STACK_BALANCE 0x0010
#define APP_SYSLOCALES_STOPPED_IN_KEY 0x0020

/* k32.suspend, one bit per check the suspend program makes (win32-gaps). */
#define APP_SUSPEND_COUNTS 0x0001
#define APP_SUSPEND_STOPPED 0x0002
#define APP_SUSPEND_WAITING 0x0004
#define APP_SUSPEND_UNSTARTED 0x0008
#define APP_SUSPEND_OWN 0x0010
#define APP_SUSPEND_ENDED 0x0020
#define APP_SUSPEND_STACK_BALANCE 0x0040
#define APP_SUSPEND_OFTEN 0x0080

/* k32.events, one bit per check the events program makes (C1). */
#define APP_EVENTS_UNNAMED 0x0001
#define APP_EVENTS_MANUAL 0x0002
#define APP_EVENTS_AUTOMATIC 0x0004
#define APP_EVENTS_WAKE 0x0008
#define APP_EVENTS_NAMED 0x0010
#define APP_EVENTS_CLOSE 0x0020
#define APP_EVENTS_STACK_BALANCE 0x0040
#define APP_EVENTS_PULSE 0x0080
#define APP_EVENTS_CALLS 0x0100
#define APP_EVENTS_CALLS_WAKE 0x0200
#define APP_EVENTS_CALLS_LEAVE 0x0400

/* k32.mapping, one bit per check the file-mapping program makes (C1, Q42SYS's answers). */
#define APP_MAPPING_ANONYMOUS 0x0001
#define APP_MAPPING_VIEWS 0x0002
#define APP_MAPPING_REFUSALS 0x0004
#define APP_MAPPING_NAMED 0x0008
#define APP_MAPPING_CLOSE 0x0010
#define APP_MAPPING_STACK_BALANCE 0x0020
#define APP_MAPPING_OFFSETS 0x0040
#define APP_MAPPING_LARGE 0x0080

/* k32.stack, one bit per check its program makes of its threads' stacks (Q125STK). */
#define APP_STACK_HEADER 0x0001
#define APP_STACK_RESERVED 0x0002
#define APP_STACK_BUFFER 0x0004
#define APP_STACK_DEEP 0x0008
#define APP_STACK_THREADS 0x0010
#define APP_STACK_OTHER 0x0020
#define APP_STACK_ENDS 0x0040

/* k32.mapping_file, one bit per check the program mapping files on C: makes (ADR-201). */
#define APP_MAPFILE_FILL 0x0001
#define APP_MAPFILE_SIZES 0x0002
#define APP_MAPFILE_WRITE_BACK 0x0004
#define APP_MAPFILE_HELD 0x0008
#define APP_MAPFILE_VIEWS 0x0010
#define APP_MAPFILE_EXIT 0x0020
#define APP_MAPFILE_COPY 0x0040
#define APP_MAPFILE_READ_INTO 0x0080
#define APP_MAPFILE_TWO_MAPS 0x0100
#define APP_MAPFILE_STACK_BALANCE 0x0200

/* k32.disk_programs, one bit per check the program starting programs from C: makes (ADR-200). */
#define APP_DISKPROG_FULL 0x0001
#define APP_DISKPROG_RELATIVE 0x0002
#define APP_DISKPROG_SEARCH 0x0004
#define APP_DISKPROG_APPNAME 0x0008
#define APP_DISKPROG_LIBRARY 0x0010
#define APP_DISKPROG_REFUSED 0x0020
#define APP_DISKPROG_BUSY 0x0040
#define APP_DISKPROG_STACK_BALANCE 0x0080
#define APP_DISKPROG_LOAD_LIBRARY 0x0100
#define APP_DISKPROG_LOAD_IMPORTS 0x0200
#define APP_DISKPROG_HANDLE_PATH 0x0400
#define APP_DISKPROG_WINDOWS 0x0800
#define APP_DISKPROG_SAME_PATH 0x1000
#define APP_DISKPROG_BLANKS 0x2000

/* k32.mapping_shared, one bit per check each of the two sharing processes makes. */
#define APP_MAPSHARE_MAPPED 0x0001
#define APP_MAPSHARE_SEEN 0x0002
#define APP_MAPSHARE_SAME_PLACE 0x0004
#define APP_MAPSHARE_RELEASED 0x0008

/* k32.atoms, one bit per check the atoms program makes (C1, Q42SYS's answers). */
#define APP_ATOMS_GLOBAL 0x0001
#define APP_ATOMS_INTEGER 0x0002
#define APP_ATOMS_LOCAL 0x0004
#define APP_ATOMS_SHORT_BUFFER 0x0008
#define APP_ATOMS_STACK_BALANCE 0x0010
#define APP_ATOMS_WIDE 0x0020

/* advapi32.registry, one bit per check the registry program makes (C1, Q42SYS and Q58REG). */
#define APP_REGISTRY_KEYS 0x0001
#define APP_REGISTRY_VALUES 0x0002
#define APP_REGISTRY_LISTING 0x0004
#define APP_REGISTRY_REFUSALS 0x0008
#define APP_REGISTRY_DEFAULTS 0x0010
#define APP_REGISTRY_MULTIPLE 0x0020
#define APP_REGISTRY_DELETED 0x0040
#define APP_REGISTRY_STACK_BALANCE 0x0080

/* component.volume and its twins, one bit per check the volume program makes (ADR-178). */
#define APP_VOLUME_KNOWN 0x0001
#define APP_VOLUME_SPELLINGS 0x0002
#define APP_VOLUME_OTHER_DRIVE 0x0004
#define APP_VOLUME_DIES 0x0008
#define APP_VOLUME_FULL 0x0010
#define APP_VOLUME_STACK_BALANCE 0x0020
#define APP_VOLUME_MADE 0x0040

/* component.restart, one bit per check the restart program makes (ADR-184). */
#define APP_RESTART_ALIVE 0x0001
#define APP_RESTART_CLIENT 0x0002
#define APP_RESTART_ENDED 0x0004
#define APP_RESTART_SERVER 0x0008
#define APP_RESTART_UNKNOWN 0x0010
#define APP_RESTART_STACK_BALANCE 0x0020
#define APP_RESTART_TOLD 0x0040
#define APP_RESTART_UNREADY 0x0080

/* component.tcpip_restart, one bit for each part of the network started again (ADR-699). */
#define APP_NET_RESTART_CLIENT 0x0001
#define APP_NET_RESTART_DRIVER 0x0002
#define APP_NET_RESTART_STACK 0x0004

/* winsock.link and its twins, one bit per check their program makes (ADR-702). */
#define APP_NET_LINK_STATUS 0x0001
#define APP_NET_LINK_REFUSED 0x0002
#define APP_NET_LINK_POINTERS 0x0004
#define APP_NET_LINK_BYTES 0x0008
#define APP_NET_LINK_LIES 0x0010
#define APP_NET_LINK_ENDED 0x0020
#define APP_NET_LINK_FULL 0x0040
#define APP_NET_LINK_TURNS 0x0080
#define APP_NET_LINK_DIES 0x0100
#define APP_NET_LINK_NONE 0x0200
#define APP_NET_LINK_STACK_BALANCE 0x0400
#define APP_NET_LINK_UNWRITABLE 0x0800
#define APP_NET_LINK_CONFIGURE 0x1000

/* winsock.sockets and its twins, one bit per check their program makes (ADR-703). */
#define APP_SOCKETS_MADE 0x0001
#define APP_SOCKETS_NOT_ONE 0x0002
#define APP_SOCKETS_TALK 0x0004
#define APP_SOCKETS_REFUSED 0x0008
#define APP_SOCKETS_KERNEL 0x0010
#define APP_SOCKETS_COPIES 0x0020
#define APP_SOCKETS_CHILD 0x0040
#define APP_SOCKETS_MANY 0x0080
#define APP_SOCKETS_NAMES 0x0100
#define APP_SOCKETS_LEFT 0x0200
#define APP_SOCKETS_LEFT_ASKING 0x0400
#define APP_SOCKETS_NO_ROOM 0x0800
#define APP_SOCKETS_DIES 0x1000
#define APP_SOCKETS_STACK_BALANCE 0x2000
#define APP_SOCKETS_RESTART 0x4000

/* winsock.wait and its twin, one bit per check their program makes (ADR-703). */
#define APP_NET_WAIT_ONE 0x0001
#define APP_NET_WAIT_TIME 0x0002
#define APP_NET_WAIT_MANY 0x0004
#define APP_NET_WAIT_CLOSED 0x0008
#define APP_NET_WAIT_TOGETHER 0x0010
#define APP_NET_WAIT_ENDED 0x0020
#define APP_NET_WAIT_NETWORK 0x0040
#define APP_NET_WAIT_REFUSED 0x0080
#define APP_NET_WAIT_RESTART 0x0100
#define APP_NET_WAIT_STACK_BALANCE 0x0200
#define APP_NET_WAIT_IN_TURN 0x0400

/* winsock.files, one bit per check its program makes (ADR-703). */
#define APP_NET_FILES_PASS 0x0001
#define APP_NET_FILES_WAITS 0x0002
#define APP_NET_FILES_MUCH 0x0004
#define APP_NET_FILES_ENDS 0x0008
#define APP_NET_FILES_REFUSED 0x0010
#define APP_NET_FILES_CLOSED 0x0020
#define APP_NET_FILES_NO_FILE 0x0040
#define APP_NET_FILES_NOTES 0x0080
#define APP_NET_FILES_ALL_CLOSED 0x0100
#define APP_NET_FILES_PROGRAM_ENDS 0x0200
#define APP_NET_FILES_STACK_BALANCE 0x0400
#define APP_NET_FILES_OVERLAPPED 0x0800

/* winsock.loopback, one bit per check its program makes (ADR-704). */
#define APP_LOOPBACK_STREAM 0x0001
#define APP_LOOPBACK_MUCH 0x0002
#define APP_LOOPBACK_DATAGRAMS 0x0004
#define APP_LOOPBACK_NO_WAITING 0x0008
#define APP_LOOPBACK_SELECT_TIMES 0x0010
#define APP_LOOPBACK_TIME_LIMIT 0x0020
#define APP_LOOPBACK_CALLERS 0x0040
#define APP_LOOPBACK_HOOK 0x0080
#define APP_LOOPBACK_MANY 0x0100
#define APP_LOOPBACK_REFUSED 0x0200
#define APP_LOOPBACK_CLEANUP 0x0400
#define APP_LOOPBACK_STACK_BALANCE 0x0800
#define APP_LOOPBACK_NAMES 0x1000
#define APP_LOOPBACK_OUTSIDE 0x2000
#define APP_LOOPBACK_ODD 0x4000
#define APP_LOOPBACK_SEEN_AT_ONCE 0x8000

/* winsock.thread_ends and winsock.server_ends, one bit per check their program makes (ADR-704). */
#define APP_WINSOCK_ENDS_WAITING 0x0001
#define APP_WINSOCK_ENDS_GOES_ON 0x0002
#define APP_WINSOCK_ENDS_STACK_BALANCE 0x0004
#define APP_WINSOCK_ENDS_BESIDE 0x0008

/* gui.socket_messages, one bit per check its program makes (ADR-708). */
#define APP_SOCKET_MESSAGES_DATAGRAMS 0x0001
#define APP_SOCKET_MESSAGES_FULL 0x0002
#define APP_SOCKET_MESSAGES_CALLERS 0x0004
#define APP_SOCKET_MESSAGES_HANDLES 0x0008
#define APP_SOCKET_MESSAGES_PROGRAM_ENDS 0x0010
#define APP_SOCKET_MESSAGES_SHUT 0x0020
#define APP_SOCKET_MESSAGES_CUT 0x0040
#define APP_SOCKET_MESSAGES_AGAIN 0x0080
#define APP_SOCKET_MESSAGES_NETWORK_ENDS 0x0100
#define APP_SOCKET_MESSAGES_STACK_BALANCE 0x0200
#define APP_SOCKET_MESSAGES_URGENT 0x0400
#define APP_SOCKET_MESSAGES_BEHIND 0x0800

/* gui.name_messages, one bit per check its program makes (ADR-713). */
#define APP_NAME_MESSAGES_SERVICE 0x0001
#define APP_NAME_MESSAGES_MANY 0x0002
#define APP_NAME_MESSAGES_FULL 0x0004
#define APP_NAME_MESSAGES_UNHEARD 0x0008
#define APP_NAME_MESSAGES_TOO_MANY 0x0010
#define APP_NAME_MESSAGES_CLEANUP 0x0020
#define APP_NAME_MESSAGES_LIBRARY 0x0040
#define APP_NAME_MESSAGES_STACK_BALANCE 0x0080

/* component.wave, one bit per check the wave device's program makes (ADR-386). */
#define APP_WAVE_DEVICES 0x0001
#define APP_WAVE_NOT_OPEN 0x0002
#define APP_WAVE_BAD_FORMAT 0x0004
#define APP_WAVE_OPENED 0x0008
#define APP_WAVE_BUSY 0x0010
#define APP_WAVE_FINISHED 0x0020
#define APP_WAVE_CLOSED 0x0040
#define APP_WAVE_STACK_BALANCE 0x0080
#define APP_WAVE_LARGE 0x0100
#define APP_WAVE_ROOM 0x0200

/* component.fm and its kin, one bit per check the FM chip's program makes (ADR-729). */
#define APP_FM_VOICES 0x0001
#define APP_FM_NOT_OPEN 0x0002
#define APP_FM_BUSY 0x0004
#define APP_FM_FULL 0x0008
#define APP_FM_BAD_POINTER 0x0010
#define APP_FM_BAD_CALL 0x0020
#define APP_FM_PLAYED 0x0040
#define APP_FM_CLOSED 0x0080
#define APP_FM_CHILD 0x0100
#define APP_FM_AGAIN 0x0200
#define APP_FM_NONE 0x0400
#define APP_FM_RESTARTED 0x0800
#define APP_FM_LOST 0x1000
#define APP_FM_STACK_BALANCE 0x2000

/* dsound.buffers, one bit per check its program makes of DirectSound's buffers (ADR-492). */
#define APP_SOUND_BUFFERS_MADE 0x0001
#define APP_SOUND_BUFFERS_SET 0x0002
#define APP_SOUND_BUFFERS_REFUSED 0x0004
#define APP_SOUND_BUFFERS_MANY 0x0008
#define APP_SOUND_BUFFERS_GIVEN_BACK 0x0010
#define APP_SOUND_BUFFERS_ORPHANS 0x0020
#define APP_SOUND_BUFFERS_NO_DEVICE 0x0040

/* dsound.mix, one bit per check its program makes of DirectSound's buffers mixed (ADR-493). */
#define APP_SOUND_MIX_MADE 0x0001
#define APP_SOUND_MIX_MOVED 0x0002
#define APP_SOUND_MIX_ENDED 0x0004
#define APP_SOUND_MIX_WRAPPED 0x0008
#define APP_SOUND_MIX_STOPPED 0x0010

/* gui.winmm_waveout, one bit per check WINMM's waveOut program makes (ADR-387). */
#define APP_WINMM_DEVICES 0x0001
#define APP_WINMM_QUERY 0x0002
#define APP_WINMM_TEXT 0x0004
#define APP_WINMM_OPEN 0x0008
#define APP_WINMM_ALLOCATED 0x0010
#define APP_WINMM_DONE 0x0020
#define APP_WINMM_POSITION 0x0040
#define APP_WINMM_UNPREPARED 0x0080
#define APP_WINMM_STILL_PLAYING 0x0100
#define APP_WINMM_CLOSED 0x0200
#define APP_WINMM_STACK_BALANCE 0x0400
#define APP_WINMM_PAUSED_WRITE 0x0800
#define APP_WINMM_RESET_UNWRITTEN 0x1000

/* gui.winmm_playsound, one bit per check WINMM's PlaySound program makes (ADR-388). */
#define APP_PLAYSOUND_ALIAS 0x0001
#define APP_PLAYSOUND_MISSING 0x0002
#define APP_PLAYSOUND_NO_FILE 0x0004
#define APP_PLAYSOUND_FILE 0x0008
#define APP_PLAYSOUND_MEMORY 0x0010
#define APP_PLAYSOUND_RESOURCE 0x0020
#define APP_PLAYSOUND_ASYNC 0x0040
#define APP_PLAYSOUND_LOOP 0x0080
#define APP_PLAYSOUND_ALIAS_ID 0x0100
#define APP_PLAYSOUND_DEFAULT 0x0200
#define APP_PLAYSOUND_STACK_BALANCE 0x0400
#define APP_PLAYSOUND_MMIO 0x0800
#define APP_PLAYSOUND_MMIO_SEEK 0x1000
#define APP_PLAYSOUND_MMIO_IN_PLACE 0x2000
#define APP_PLAYSOUND_MMIO_SET_BUFFER 0x4000

/* gui.winmm_midi, one bit per check its program makes of MCI's sequencer (ADR-731). */
#define APP_MIDI_OPENED 0x0001
#define APP_MIDI_PORT 0x0002
#define APP_MIDI_WHOLE 0x0004
#define APP_MIDI_AT_ITS_END 0x0008
#define APP_MIDI_PART 0x0010
#define APP_MIDI_PAUSED 0x0020
#define APP_MIDI_STOPPED 0x0040
#define APP_MIDI_SLOWER 0x0080
#define APP_MIDI_IN_USE 0x0100
#define APP_MIDI_SUPERSEDED 0x0200
#define APP_MIDI_CLOSED 0x0400
#define APP_MIDI_STACK_BALANCE 0x0800

/* gui.pinball_calls, one bit per check of the calls NT 4.0's 3D Pinball needs (ADR-395, 396). */
#define APP_PINBALL_MCI_OPEN 0x0001
#define APP_PINBALL_MCI_NO_DEVICE 0x0002
#define APP_PINBALL_STACK_BALANCE 0x0004
#define APP_PINBALL_DISPLAY 0x0008
#define APP_PINBALL_PALETTE 0x0010
#define APP_PINBALL_PAL_COLORS 0x0020

/* gui.winmm_time, one bit per check WINMM's time program makes (ADR-389). */
#define APP_TIME_STEPS 0x0001
#define APP_TIME_CAPS 0x0002
#define APP_TIME_ONESHOT 0x0004
#define APP_TIME_PERIODIC 0x0008
#define APP_TIME_KILL 0x0010
#define APP_TIME_BAD 0x0020
#define APP_TIME_EVENT 0x0040
#define APP_TIME_SELF_KILL 0x0080
#define APP_TIME_STACK_BALANCE 0x0100
#define APP_TIME_SYSTEM 0x0200
#define APP_TIME_KILL_RUNNING 0x0400
#define APP_TIME_ONE_THREAD 0x0800
#define APP_TIME_NONE_BESIDE 0x1000
#define APP_TIME_CATCH_UP 0x2000
#define APP_TIME_MANY 0x4000

/* gui.display_owners, one bit per check on other threads' windows at a change of size (ADR-728). */
#define APP_OWNERS_LEFT 0x0001
#define APP_OWNERS_ASKED 0x0002
#define APP_OWNERS_ORDER 0x0004
#define APP_OWNERS_ALONE 0x0008
#define APP_OWNERS_PLACED 0x0010
#define APP_OWNERS_WOKEN 0x0020
#define APP_OWNERS_BACK 0x0040
#define APP_OWNERS_FULLSCREEN 0x0080
#define APP_OWNERS_ENDED 0x0100
#define APP_OWNERS_SHOWN 0x0200
#define APP_OWNERS_FORGOTTEN 0x0400
#define APP_OWNERS_TOLD 0x0800

/* gui.arrange_owners, one bit per check on another thread's windows shown and arranged (ADR-728).
 */
#define APP_HANDED_MAXIMIZED 0x0001
#define APP_HANDED_OPENED 0x0002
#define APP_HANDED_TAKEN 0x0004
#define APP_HANDED_OWN 0x0008
#define APP_HANDED_LEFT 0x0010
#define APP_HANDED_CASCADE 0x0020
#define APP_HANDED_KEPT_OUT 0x0040
#define APP_HANDED_TILE 0x0080
#define APP_HANDED_WITHIN 0x0100
#define APP_HANDED_NO_ACTIVATE 0x0200
#define APP_HANDED_ENDED 0x0400
#define APP_HANDED_DRAWN 0x0800

/* gui.owned_popups, one bit per check on the windows another window owns as it is minimized. */
#define APP_OWNED_CLOSED 0x0001
#define APP_OWNED_OPENED 0x0002
#define APP_OWNED_CLOSED_FROM_HERE 0x0004
#define APP_OWNED_OPENED_FROM_HERE 0x0008
#define APP_OWNED_OPENED_AGAIN 0x0010
#define APP_OWNED_CLOSED_AGAIN 0x0020
#define APP_OWNED_ASKED_FROM_HERE 0x0040
#define APP_OWNED_ENDED 0x0080

/* gui.owner_corners, one bit per owner-drawn control painted again in two corners. */
#define APP_CORNERS_BUTTON 0x0001
#define APP_CORNERS_LIST 0x0002
#define APP_CORNERS_COMBO 0x0004

/* gui.shown_placed, one bit per check on a hidden window placed and shown by one call. */
#define APP_SHOWN_TOP 0x0001
#define APP_SHOWN_CHILD 0x0002
#define APP_SHOWN_CLIPPED 0x0004
#define APP_SHOWN_ITS_OWN 0x0008
#define APP_SHOWN_MOVED 0x0010
#define APP_SHOWN_IN_PLACE 0x0020
#define APP_SHOWN_ON_TOP 0x0040
#define APP_SHOWN_ACTIVE 0x0080
#define APP_SHOWN_HIDDEN 0x0100

/* gui.placed_gone, one bit per way a window goes between being placed and its turn. */
#define APP_PLACED_GONE_OTHERS 0x0001
#define APP_PLACED_GONE_CLIPPED 0x0002
#define APP_PLACED_GONE_MAXIMIZED 0x0004

/* gui.button_looks, one bit per kind of place a button's text or its picture takes. */
#define APP_LOOKS_ALIGNED 0x0001
#define APP_LOOKS_IN_LINES 0x0002
#define APP_LOOKS_CUT 0x0004
#define APP_LOOKS_BESIDE 0x0008
#define APP_LOOKS_MARK_AND_LINES 0x0010
#define APP_LOOKS_GROUPED 0x0020
#define APP_LOOKS_PICTURED 0x0040
#define APP_LOOKS_HELD_MARK 0x0080
#define APP_LOOKS_HELD_DEFAULT 0x0100

/* gui.display_modes, one bit per check of the display settings program (ADR-405). */
#define APP_MODES_LIST 0x0001
#define APP_MODES_REFUSALS 0x0002
#define APP_MODES_TESTED 0x0004
#define APP_MODES_CHANGED 0x0008
#define APP_MODES_METRICS 0x0010
#define APP_MODES_PLACED 0x0020
#define APP_MODES_BACK 0x0040
#define APP_MODES_KEPT 0x0080
#define APP_MODES_STACK_BALANCE 0x0100
#define APP_MODES_TASKBAR 0x0200
#define APP_MODES_WALLPAPER 0x0400

/* gui.draw_speed: the drawing program got to its end, and no kind of drawing took too long. */
#define APP_DRAW_SPEED_ENDED 0x0001
#define APP_DRAW_SPEED_KEPT 0x0002

/* gui.display_shell, one bit per check of our shell at a change of mode (ADR-405). */
#define APP_DSHELL_STARTED 0x0001
#define APP_DSHELL_UP 0x0002
#define APP_DSHELL_BACK 0x0004
#define APP_DSHELL_ENDED 0x0008
#define APP_DSHELL_STACK_BALANCE 0x0010
#define APP_DSHELL_TIP 0x0020

/* gui.desk_pattern, one bit per check of the desktop's pattern (ADR-406). */
#define APP_PATTERN_SET 0x0001
#define APP_PATTERN_KEPT 0x0002
#define APP_PATTERN_NONE 0x0004
#define APP_PATTERN_STACK_BALANCE 0x0008

/* gui.comctl32_sheet, one bit per check of our COMCTL32's sheet and controls (ADR-407). */
#define APP_SHEET_LAID 0x0001
#define APP_SHEET_FIRST 0x0002
#define APP_SHEET_PAGES 0x0004
#define APP_SHEET_APPLY 0x0008
#define APP_SHEET_TRACKBAR 0x0010
#define APP_SHEET_UPDOWN 0x0020
#define APP_SHEET_ENDED 0x0040
#define APP_SHEET_MODAL 0x0080
#define APP_SHEET_STACK_BALANCE 0x0100
#define APP_SHEET_TABS 0x0200
#define APP_SHEET_BY_HANDLE 0x0400
#define APP_SHEET_CANCEL 0x0800
#define APP_SHEET_WHEEL 0x1000

/* gui.display_properties, one bit per check of Display Properties driven by hand (ADR-408). */
#define APP_DPROPS_OPENED 0x0001
#define APP_DPROPS_SHEET 0x0002
#define APP_DPROPS_BACKGROUND 0x0004
#define APP_DPROPS_PATTERN 0x0008
#define APP_DPROPS_SETTINGS 0x0010
#define APP_DPROPS_CHANGED 0x0020
#define APP_DPROPS_BACK 0x0040
#define APP_DPROPS_CLOSED 0x0080
#define APP_DPROPS_STACK_BALANCE 0x0100
#define APP_DPROPS_STRIP 0x0200
#define APP_DPROPS_PREVIEW 0x0400
#define APP_DPROPS_TILE 0x0800
#define APP_DPROPS_REFUSED 0x1000

/* gui.control_panel, one bit per check of the shell's ways into Display Properties (ADR-409). */
#define APP_CPANEL_STARTED 0x0001
#define APP_CPANEL_DESKTOP 0x0002
#define APP_CPANEL_FOLDER 0x0004
#define APP_CPANEL_AGAIN 0x0008
#define APP_CPANEL_OPENED 0x0010
#define APP_CPANEL_UP 0x0020
#define APP_CPANEL_ENDED 0x0040
#define APP_CPANEL_STACK_BALANCE 0x0080
#define APP_CPANEL_ICON 0x0100

/* gui.mmtask, one bit per check its program makes (ADR-390). */
#define APP_MMTASK_READY 0x0001
#define APP_MMTASK_ONE 0x0002
#define APP_MMTASK_BEEP 0x0004
#define APP_MMTASK_QUIET 0x0008
#define APP_MMTASK_BOX 0x0010
#define APP_MMTASK_AGAIN 0x0020
#define APP_MMTASK_STACK_BALANCE 0x0040

/* ddraw.object, one bit per check the program of our DDRAW.DLL's object makes (ADR-481). */
#define APP_DDRAW_OBJECT_ENUMERATE 0x0001
#define APP_DDRAW_OBJECT_CREATE 0x0002
#define APP_DDRAW_OBJECT_INTERFACES 0x0004
#define APP_DDRAW_OBJECT_RELEASED 0x0008
#define APP_DDRAW_OBJECT_INITIALIZED 0x0010
#define APP_DDRAW_OBJECT_COUNTS 0x0020
#define APP_DDRAW_OBJECT_UNLOAD 0x0040
#define APP_DDRAW_OBJECT_IMAGE 0x0080
#define APP_DDRAW_OBJECT_STACK_BALANCE 0x0100
#define APP_DDRAW_OBJECT_DIRECT3D 0x0200

/* ddraw.display, one bit per check its program makes of what DDRAW.DLL says (ADR-483). */
#define APP_DDRAW_DISPLAY_CAPS 0x0001
#define APP_DDRAW_DISPLAY_CAPS_REFUSED 0x0002
#define APP_DDRAW_DISPLAY_VIDEO_MEMORY 0x0004
#define APP_DDRAW_DISPLAY_MODE 0x0008
#define APP_DDRAW_DISPLAY_MODES 0x0010
#define APP_DDRAW_DISPLAY_MODES_FILTERED 0x0020
#define APP_DDRAW_DISPLAY_LEVELS 0x0040
#define APP_DDRAW_DISPLAY_EXCLUSIVE 0x0080
#define APP_DDRAW_DISPLAY_STACK_BALANCE 0x0100

/* ddraw.surface, one bit per check its program makes of DirectDraw's surfaces (ADR-482). */
#define APP_DDRAW_SURFACE_LEVEL 0x0001
#define APP_DDRAW_SURFACE_REFUSED 0x0002
#define APP_DDRAW_SURFACE_SYSTEM 0x0004
#define APP_DDRAW_SURFACE_VIDEO 0x0008
#define APP_DDRAW_SURFACE_PRIMARY 0x0010
#define APP_DDRAW_SURFACE_LOCK 0x0020
#define APP_DDRAW_SURFACE_COUNTS 0x0040
#define APP_DDRAW_SURFACE_ENDS 0x0080
#define APP_DDRAW_SURFACE_STACK_BALANCE 0x0100
#define APP_DDRAW_SURFACE_LATER 0x0200

/* ddraw.blit, one bit per check its program makes of Blt (ADR-482). */
#define APP_DDRAW_BLIT_FILL 0x0001
#define APP_DDRAW_BLIT_FILL_REFUSED 0x0002
#define APP_DDRAW_BLIT_COPY 0x0004
#define APP_DDRAW_BLIT_OVERLAP 0x0008
#define APP_DDRAW_BLIT_STRETCH 0x0010
#define APP_DDRAW_BLIT_KEY 0x0020
#define APP_DDRAW_BLIT_REFUSED 0x0040
#define APP_DDRAW_BLIT_BUSY 0x0080
#define APP_DDRAW_BLIT_STACK_BALANCE 0x0100
#define APP_DDRAW_BLIT_OWN_KEY 0x0200
#define APP_DDRAW_BLIT_FAST 0x0400

/* ddraw.chain, one bit per check its program makes of a flip chain (ADR-485). */
#define APP_DDRAW_CHAIN_REFUSED 0x0001
#define APP_DDRAW_CHAIN_MADE 0x0002
#define APP_DDRAW_CHAIN_ATTACHED 0x0004
#define APP_DDRAW_CHAIN_TWO 0x0008
#define APP_DDRAW_CHAIN_MEMORY 0x0010
#define APP_DDRAW_CHAIN_COUNTS 0x0020
#define APP_DDRAW_CHAIN_ENDS 0x0040
#define APP_DDRAW_CHAIN_STACK_BALANCE 0x0080

/* ddraw.stubs, one bit per check its program makes of what is not built (ADR-480). */
#define APP_DDRAW_STUBS_FAILED 0x0001
#define APP_DDRAW_STUBS_UNWRITTEN 0x0002
#define APP_DDRAW_STUBS_STACK_BALANCE 0x0004

/* dsound.none and dsound.card, one bit per check their program makes (ADR-484). */
#define APP_DSOUND_CREATE 0x0001
#define APP_DSOUND_CREATE_REFUSED 0x0002
#define APP_DSOUND_ENUMERATE 0x0004
#define APP_DSOUND_ENUMERATE_WIDE 0x0008
#define APP_DSOUND_UNLOAD 0x0010
#define APP_DSOUND_CLASS_OBJECT 0x0020
#define APP_DSOUND_IMAGE 0x0040
#define APP_DSOUND_STACK_BALANCE 0x0080

/* dsound.device, one bit per check its program makes of DSOUND.DLL with a device (ADR-494). */
#define APP_DSOUND_DEVICE_LISTED 0x0001
#define APP_DSOUND_DEVICE_OPENED 0x0002
#define APP_DSOUND_DEVICE_QUERIED 0x0004
#define APP_DSOUND_DEVICE_CAPS 0x0008
#define APP_DSOUND_DEVICE_LEVELS 0x0010
#define APP_DSOUND_DEVICE_MADE 0x0020
#define APP_DSOUND_DEVICE_REFUSED 0x0040
#define APP_DSOUND_DEVICE_PRIMARY 0x0080
#define APP_DSOUND_DEVICE_CONTROLS 0x0100
#define APP_DSOUND_DEVICE_LOCKED 0x0200
#define APP_DSOUND_DEVICE_CURSORS 0x0400
#define APP_DSOUND_DEVICE_3D 0x0800
#define APP_DSOUND_DEVICE_DUPLICATED 0x1000
#define APP_DSOUND_DEVICE_ORPHANED 0x2000
#define APP_DSOUND_DEVICE_STACK_BALANCE 0x4000

/* dsound.play and dsound.stream, one bit per check of DSOUND.DLL's buffers played (ADR-494). */
#define APP_DSOUND_PLAY_MADE 0x0001
#define APP_DSOUND_PLAY_MOVED 0x0002
#define APP_DSOUND_PLAY_ENDED 0x0004
#define APP_DSOUND_PLAY_CONTROLLED 0x0008
#define APP_DSOUND_PLAY_REFILLED 0x0010
#define APP_DSOUND_PLAY_WRAPPED 0x0020
#define APP_DSOUND_PLAY_STOPPED 0x0040

/* ddraw.vblank, one bit per check its program makes of the refresh (ADR-486). */
#define APP_DDRAW_VBLANK_FREQUENCY 0x0001
#define APP_DDRAW_VBLANK_STATUS 0x0002
#define APP_DDRAW_VBLANK_SCAN_LINE 0x0004
#define APP_DDRAW_VBLANK_BEGIN 0x0008
#define APP_DDRAW_VBLANK_END 0x0010
#define APP_DDRAW_VBLANK_REFUSED 0x0020
#define APP_DDRAW_VBLANK_NO_OBJECT 0x0040
#define APP_DDRAW_VBLANK_STACK_BALANCE 0x0080
#define APP_DDRAW_VBLANK_ORDER 0x0100

/* ddraw.mode, one bit per check its program makes of the level and the mode (ADR-487). */
#define APP_DDRAW_MODE_LEVEL 0x0001
#define APP_DDRAW_MODE_SET 0x0002
#define APP_DDRAW_MODE_DESCRIBED 0x0004
#define APP_DDRAW_MODE_PROBE 0x0008
#define APP_DDRAW_MODE_SECOND_FORM 0x0010
#define APP_DDRAW_MODE_REFUSED 0x0020
#define APP_DDRAW_MODE_GIVEN_BACK 0x0040
#define APP_DDRAW_MODE_RESTORED 0x0080
#define APP_DDRAW_MODE_RELEASED 0x0100
#define APP_DDRAW_MODE_STACK_BALANCE 0x0200
#define APP_DDRAW_MODE_NOT_HELD 0x0400
#define APP_DDRAW_MODE_HELD_ELSEWHERE 0x0800

/* ddraw.dc: GDI drawing on surfaces through GetDC (Q124DC). */
#define APP_DDRAW_DC_MADE 0x0001
#define APP_DDRAW_DC_BUSY 0x0002
#define APP_DDRAW_DC_SYSTEM 0x0004
#define APP_DDRAW_DC_BARE 0x0008
#define APP_DDRAW_DC_PRIMARY 0x0010
#define APP_DDRAW_DC_OTHER_FORMATS 0x0020
#define APP_DDRAW_DC_ENDED 0x0040
#define APP_DDRAW_DC_STACK_BALANCE 0x0080

/* ddraw.clipper: blits cut to a window's visible part and to a list (Q123KEY). */
#define APP_DDRAW_CLIPPER_MADE 0x0001
#define APP_DDRAW_CLIPPER_WINDOW 0x0002
#define APP_DDRAW_CLIPPER_COVERED 0x0004
#define APP_DDRAW_CLIPPER_COPIED 0x0008
#define APP_DDRAW_CLIPPER_LISTED 0x0010
#define APP_DDRAW_CLIPPER_REFUSED 0x0020
#define APP_DDRAW_CLIPPER_ENDED 0x0040
#define APP_DDRAW_CLIPPER_STACK_BALANCE 0x0080

/* ddraw.primary: a 256-colour primary with no back buffer, drawn on straight (Q123KEY). */
#define APP_DDRAW_PRIMARY_MADE 0x0001
#define APP_DDRAW_PRIMARY_REFUSED 0x0002
#define APP_DDRAW_PRIMARY_KEPT_POINTER 0x0004
#define APP_DDRAW_PRIMARY_DRAWN 0x0008
#define APP_DDRAW_PRIMARY_LOST 0x0010
#define APP_DDRAW_PRIMARY_ENDED 0x0020
#define APP_DDRAW_PRIMARY_STACK_BALANCE 0x0040

/* ddraw.palette: DirectDraw's palettes and a 256-colour chain (Q122PAL). */
#define APP_DDRAW_PALETTE_FLAGS 0x0001
#define APP_DDRAW_PALETTE_REFUSED 0x0002
#define APP_DDRAW_PALETTE_WORDS 0x0004
#define APP_DDRAW_PALETTE_MADE 0x0008
#define APP_DDRAW_PALETTE_HELD 0x0010
#define APP_DDRAW_PALETTE_RANGES 0x0020
#define APP_DDRAW_PALETTE_SHOWN 0x0040
#define APP_DDRAW_PALETTE_ENDED 0x0080
#define APP_DDRAW_PALETTE_STACK_BALANCE 0x0100

/* ddraw.flip, one bit per check its program makes of a chain on the screen (ADR-488). */
#define APP_DDRAW_FLIP_MADE 0x0001
#define APP_DDRAW_FLIP_DRAWN 0x0002
#define APP_DDRAW_FLIP_MOVED 0x0004
#define APP_DDRAW_FLIP_TARGET 0x0008
#define APP_DDRAW_FLIP_REFUSED 0x0010
#define APP_DDRAW_FLIP_STILL_DRAWING 0x0020
#define APP_DDRAW_FLIP_PACED 0x0040
#define APP_DDRAW_FLIP_LOST 0x0080
#define APP_DDRAW_FLIP_ENDED 0x0100
#define APP_DDRAW_FLIP_STACK_BALANCE 0x0200

/* ddraw.lost, one bit per check its program makes of a chain lost and restored (ADR-489). */
#define APP_DDRAW_LOST_SETUP 0x0001
#define APP_DDRAW_LOST_AWAY 0x0002
#define APP_DDRAW_LOST_AGAIN 0x0004
#define APP_DDRAW_LOST_RESTORED 0x0008
#define APP_DDRAW_LOST_SYSTEM_KEPT 0x0010
#define APP_DDRAW_LOST_ENDED 0x0020
#define APP_DDRAW_LOST_STACK_BALANCE 0x0040
#define APP_DDRAW_LOST_AWAY_REFUSED 0x0080
#define APP_DDRAW_LOST_WINDOW_GONE 0x0100
#define APP_DDRAW_LOST_ICON_FITS 0x0200
#define APP_DDRAW_LOST_CAME_BACK 0x0400
#define APP_DDRAW_LOST_ANOTHER 0x0800

/* ddraw.gdi, one bit per check its program makes of the GDI surface (ADR-490). */
#define APP_DDRAW_GDI_NOT_FOUND 0x0001
#define APP_DDRAW_GDI_NORMAL_PRIMARY 0x0002
#define APP_DDRAW_GDI_CHAIN_FRONT 0x0004
#define APP_DDRAW_GDI_AFTER_FLIP 0x0008
#define APP_DDRAW_GDI_FLIPPED_TO 0x0010
#define APP_DDRAW_GDI_FLIPS_ON 0x0020
#define APP_DDRAW_GDI_LOST 0x0040
#define APP_DDRAW_GDI_RESTORED 0x0080
#define APP_DDRAW_GDI_ENDED 0x0100
#define APP_DDRAW_GDI_STACK_BALANCE 0x0200

/* ddraw.demo: hand.shell's DirectDraw demo, run for thirty frames (ADR-488). */
#define APP_DDRAW_DEMO_STARTED 0x0001
#define APP_DDRAW_DEMO_DRAWN 0x0002
#define APP_DDRAW_DEMO_ENDED 0x0004

/* fs.mount, one bit per check the mount program makes (ADR-178). */
#define APP_FS_MOUNT_PRESENT 0x0001
#define APP_FS_MOUNT_MISSING 0x0002
#define APP_FS_MOUNT_FREE_SPACE 0x0004
#define APP_FS_MOUNT_STACK_BALANCE 0x0008
#define APP_FS_MOUNT_DRIVE_TYPES 0x0010
#define APP_FS_MOUNT_VOLUME 0x0020
#define APP_FS_MOUNT_FREE_SPACE_EX 0x0040

/* fs.unmounted, one bit per check the unmounted program makes (ADR-183). */
#define APP_FS_UNMOUNTED_NAMES 0x0001
#define APP_FS_UNMOUNTED_FILES 0x0002
#define APP_FS_UNMOUNTED_VOLUME 0x0004
#define APP_FS_UNMOUNTED_STACK_BALANCE 0x0008

/* fs.cd, one bit per check the CD program makes with a disc in (ADR-466). */
#define APP_FS_CD_LIST 0x0001
#define APP_FS_CD_READ 0x0002
#define APP_FS_CD_BIG 0x0004
#define APP_FS_CD_NAMES 0x0008
#define APP_FS_CD_REFUSED 0x0010
#define APP_FS_CD_VOLUME 0x0020
#define APP_FS_CD_STACK_BALANCE 0x0040
#define APP_FS_CD_TYPE 0x0080
#define APP_FS_CD_MANY 0x0100

/* fs.cd_empty, the same program built for an empty drive (Q77DRV nomedia). */
#define APP_FS_CD_EMPTY_NAMES 0x0001
#define APP_FS_CD_EMPTY_VOLUME 0x0002
#define APP_FS_CD_EMPTY_STACK_BALANCE 0x0004
#define APP_FS_CD_EMPTY_TYPE 0x0008

/* fs.cd_change, one bit per check the disc-change program makes (ADR-466, Q77MED). */
#define APP_FS_CD_CHANGE_SWAPPED 0x0001
#define APP_FS_CD_CHANGE_NEW 0x0002
#define APP_FS_CD_CHANGE_BACK 0x0004
#define APP_FS_CD_CHANGE_STACK_BALANCE 0x0008

/* gui.cd_drive, one bit per check of the CD-ROM drive in the shell (ADR-467). */
#define APP_GUI_CD_DRIVE_INFO 0x0001
#define APP_GUI_CD_DRIVE_TREE 0x0002
#define APP_GUI_CD_DRIVE_ROW 0x0004

/* fs.remount, one bit per check the remount program makes (ADR-183). */
#define APP_FS_REMOUNT_BEFORE 0x0001
#define APP_FS_REMOUNT_UNMOUNTED 0x0002
#define APP_FS_REMOUNT_MOUNTED 0x0004
#define APP_FS_REMOUNT_STALE 0x0008
#define APP_FS_REMOUNT_STACK_BALANCE 0x0010

/* vwin32.read, one bit per check the sector reading program makes (ADR-601). */
#define APP_VWIN32_READ_BOOT 0x0001
#define APP_VWIN32_READ_OPEN_FILE 0x0002
#define APP_VWIN32_READ_LONG 0x0004
#define APP_VWIN32_READ_END 0x0008
#define APP_VWIN32_READ_STACK_BALANCE 0x0010

/* vwin32.write, one bit per check the sector writing program makes (ADR-602). */
#define APP_VWIN32_WRITE_OPEN_FILE 0x0001
#define APP_VWIN32_WRITE_DIRECTORY 0x0002
#define APP_VWIN32_WRITE_FREE_SPACE 0x0004
#define APP_VWIN32_WRITE_LONG 0x0008
#define APP_VWIN32_WRITE_INI 0x0010
#define APP_VWIN32_WRITE_WATCHED 0x0020
#define APP_VWIN32_WRITE_ENDED 0x0040
#define APP_VWIN32_WRITE_STACK_BALANCE 0x0080
#define APP_VWIN32_WRITE_BESIDE 0x0100

/* vwin32.disk, one bit per check of an empty disk made into a drive (ADR-602). */
#define APP_VWIN32_DISK_BLANK 0x0001
#define APP_VWIN32_DISK_UNLOCKED 0x0002
#define APP_VWIN32_DISK_WHOLE 0x0004
#define APP_VWIN32_DISK_RECORD 0x0008
#define APP_VWIN32_DISK_PARAMETERS 0x0010
#define APP_VWIN32_DISK_FORMATTED 0x0020
#define APP_VWIN32_DISK_FILE 0x0040
#define APP_VWIN32_DISK_AGAIN 0x0080
#define APP_VWIN32_DISK_STACK_BALANCE 0x0100
#define APP_VWIN32_DISK_KEPT_SHAPE 0x0200
#define APP_VWIN32_DISK_INI_IN_MEMORY 0x0400
#define APP_VWIN32_DISK_INI_ON_DISK 0x0800

/* fs.profile, one bit per check the profile files program makes (ADR-191). */
#define APP_FS_PROFILE_CACHE 0x0001
#define APP_FS_PROFILE_EVICT 0x0002
#define APP_FS_PROFILE_MISSING 0x0004
#define APP_FS_PROFILE_DELETED 0x0008
#define APP_FS_PROFILE_STAND_IN 0x0010
#define APP_FS_PROFILE_UNMOUNT 0x0020
#define APP_FS_PROFILE_STACK_BALANCE 0x0040
#define APP_FS_PROFILE_CUT 0x0080
#define APP_FS_PROFILE_BY_TIME 0x0100
#define APP_FS_PROFILE_NEW 0x0200

/* k32.profile_blank: a section into a file of blank lines goes first (W1's ACROREAD.INI). */
#define APP_PROFILE_BLANK_FIRST 0x0001
#define APP_PROFILE_BLANK_READ 0x0002
#define APP_PROFILE_BLANK_OTHER 0x0004

/* fs.profile_killed, one bit per check the killed holder's program makes (ADR-191). */
#define APP_PROFILE_KILLED_HELD 0x0001
#define APP_PROFILE_KILLED_AFTER 0x0002
#define APP_PROFILE_KILLED_STACK_BALANCE 0x0004

/* fs.files, one bit per check the files program makes (ADR-179). */
#define APP_FS_FILES_CREATE 0x0001
#define APP_FS_FILES_READ 0x0002
#define APP_FS_FILES_DISPOSITIONS 0x0004
#define APP_FS_FILES_SHARING 0x0008
#define APP_FS_FILES_END 0x0010
#define APP_FS_FILES_DUPLICATE 0x0020
#define APP_FS_FILES_DISK_FILE 0x0040
#define APP_FS_FILES_CHILD_END 0x0080
#define APP_FS_FILES_STACK_BALANCE 0x0100
#define APP_FS_FILES_LOCKS 0x0200
#define APP_FS_FILES_COPY 0x0400
#define APP_FS_FILES_NUL 0x0800
#define APP_FS_FILES_LFILE 0x1000
#define APP_FS_FILES_DEVICES 0x2000
#define APP_FS_FILES_HFILE 0x4000
#define APP_FS_FILES_TEMP 0x8000

/* fs.opens: files found and opened as Q70FIO had Windows 95 do it. */
#define APP_FS_OPENS_SEARCH 0x0001
#define APP_FS_OPENS_OPENFILE 0x0002
#define APP_FS_OPENS_NOBUFFER 0x0004
#define APP_FS_OPENS_NARROWED 0x0008
#define APP_FS_OPENS_OVERLAPPED 0x0010
#define APP_FS_OPENS_DELETE 0x0020
#define APP_FS_OPENS_MANY 0x0040
#define APP_FS_OPENS_STACK_BALANCE 0x0080
#define APP_FS_OPENS_TEMPLATE 0x0100

/* fs.d: D:, the primary slave's FAT12 disk, beside C: (ADR-195). */
#define APP_FS_D_DRIVES 0x0001
#define APP_FS_D_VOLUME 0x0002
#define APP_FS_D_FILES 0x0004
#define APP_FS_D_CURRENT 0x0008
#define APP_FS_D_FULL 0x0010
#define APP_FS_D_ROOT 0x0020
#define APP_FS_D_LONG 0x0040
#define APP_FS_D_STACK_BALANCE 0x0080
#define APP_FS_D_RELATIVE 0x0100
#define APP_FS_D_FULL_DIRECTORY 0x0200
#define APP_FS_D_ACROSS 0x0400
#define APP_FS_D_DRIVE_STRINGS 0x0800
#define APP_FS_D_COPY_FULL 0x1000

/* fs.dirs, one bit per check the directories program makes (ADR-179). */
#define APP_FS_DIRS_MAKE 0x0001
#define APP_FS_DIRS_CURRENT 0x0002
#define APP_FS_DIRS_REMOVE 0x0004
#define APP_FS_DIRS_DELETE 0x0008
#define APP_FS_DIRS_MOVE 0x0010
#define APP_FS_DIRS_ATTRIBUTES 0x0020
#define APP_FS_DIRS_CHILDREN 0x0040
#define APP_FS_DIRS_STACK_BALANCE 0x0080
#define APP_FS_DIRS_NAMES 0x0100

/* fs.find, one bit per check the find program makes (ADR-179). */
#define APP_FS_FIND_MADE 0x0001
#define APP_FS_FIND_LISTING 0x0002
#define APP_FS_FIND_PATTERNS 0x0004
#define APP_FS_FIND_STACK_BALANCE 0x0008

/* fs.times, one bit per check the file times program makes (ADR-179). */
#define APP_FS_TIMES_SET 0x0001
#define APP_FS_TIMES_CLOSE 0x0002
#define APP_FS_TIMES_KEPT 0x0004
#define APP_FS_TIMES_FIND 0x0008
#define APP_FS_TIMES_INFORMATION 0x0010
#define APP_FS_TIMES_REFUSALS 0x0020
#define APP_FS_TIMES_STACK_BALANCE 0x0040
#define APP_FS_TIMES_ALWAYS 0x0080
#define APP_FS_TIMES_MADE 0x0100
#define APP_FS_TIMES_FLUSHED 0x0200
#define APP_FS_TIMES_DUPLICATE 0x0400
#define APP_FS_TIMES_CLOCK 0x0800

/* gui.notepad_file, one bit per check the note program makes after Notepad (T10). */
#define APP_NOTE_CHECK_SAVED 0x0001
#define APP_NOTE_CHECK_STACK_BALANCE 0x0002

/* gui.work_area: the work area a shell sets, and maximizing into it (ADR-185). */
#define APP_WORK_AREA_SCREEN 0x0001
#define APP_WORK_AREA_SET 0x0002
#define APP_WORK_AREA_MAXIMIZED 0x0004
#define APP_WORK_AREA_CUT 0x0008
#define APP_WORK_AREA_WHOLE 0x0010

/* gui.shell: what the shell's user found of it (ADR-186). */
#define APP_SHELL_BAR 0x0001
#define APP_SHELL_STARTED 0x0002
#define APP_SHELL_BUTTONS 0x0004
#define APP_SHELL_SHUT_DOWN 0x0008
#define APP_SHELL_MINIMIZE 0x0010
#define APP_SHELL_TOPMOST 0x0020
#define APP_SHELL_BAND 0x0040
#define APP_SHELL_TIPS 0x0080
#define APP_SHELL_START_KEYS 0x0100
#define APP_SHELL_TREE 0x0200
#define APP_SHELL_LOGO 0x0400
#define APP_SHELL_BOX 0x0800
#define APP_SHELL_BUTTON_FACE 0x1000
#define APP_SHELL_BUTTON_TIP 0x2000
#define APP_SHELL_ALT_F4 0x4000
#define APP_SHELL_ASKED_BUTTONS 0x8000

/* gui.topmost: the topmost band (ADR-187). */
#define APP_TOPMOST_CREATE 0x0001
#define APP_TOPMOST_RAISE 0x0002
#define APP_TOPMOST_SET 0x0004
#define APP_TOPMOST_OWNED 0x0008
#define APP_TOPMOST_LONG 0x0010
#define APP_TOPMOST_BOTTOM 0x0020
#define APP_TOPMOST_DEFERRED 0x0040
#define APP_TOPMOST_LEFT 0x0080

/* gui.tray_icons: icons in the taskbar's notification area (ADR-675). */
#define APP_TRAY_ICONS_REFUSED 0x0001
#define APP_TRAY_ICONS_DRAWN 0x0002
#define APP_TRAY_ICONS_CHANGED 0x0004
#define APP_TRAY_ICONS_PLACES 0x0008
#define APP_TRAY_ICONS_SILENT 0x0010
#define APP_TRAY_ICONS_GONE 0x0020
#define APP_TRAY_ICONS_INACTIVE 0x0040

/* gui.minimize: Q41MDIB's top-level window minimized and restored (ADR-188). */
#define APP_MINIMIZE_ORDER 0x0001
#define APP_MINIMIZE_TOLD 0x0002
#define APP_MINIMIZE_STATE 0x0004
#define APP_MINIMIZE_RESTORE 0x0008
#define APP_MINIMIZE_REFUSED 0x0010
#define APP_MINIMIZE_BESIDE 0x0020
#define APP_MINIMIZE_HIDDEN 0x0040
#define APP_MINIMIZE_UNCOVERED 0x0080
#define APP_MINIMIZE_NEXT 0x0100
#define APP_MINIMIZE_COUNTED 0x0200
#define APP_MINIMIZE_HID_ITSELF 0x0400

/* gui.extract_icon: another program's icon taken from its file (ADR-189). */
#define APP_EXTRACT_COUNT 0x0001
#define APP_EXTRACT_FIRST 0x0002
#define APP_EXTRACT_NUMBERED 0x0004
#define APP_EXTRACT_BOTH 0x0008
#define APP_EXTRACT_NONE 0x0010

/* gui.shell_execute: ShellExecuteA starting programs and opening documents (ADR-190). */
#define APP_SHELLEXEC_PROGRAM 0x0001
#define APP_SHELLEXEC_DOCUMENT 0x0002
#define APP_SHELLEXEC_REFUSED 0x0004
#define APP_SHELLEXEC_QUOTED 0x0008
#define APP_SHELLEXEC_NO_DIRECTORY 0x0010
#define APP_SHELLEXEC_ERRORS 0x0020
#define APP_SHELLEXEC_BARE 0x0040
#define APP_SHELLEXEC_APART 0x0080
#define APP_SHELLEXEC_SHORTCUT 0x0100

/* gui.folder_keys: SHELL.EXE's folder windows worked with the keys (ADR-227). */
#define APP_FOLDER_KEYS_BROWSE 0x0001
#define APP_FOLDER_KEYS_MAKE 0x0002
#define APP_FOLDER_KEYS_DELETE 0x0004
#define APP_FOLDER_KEYS_OPEN 0x0008
#define APP_FOLDER_KEYS_CLOSED 0x0010
#define APP_FOLDER_KEYS_PROGRAM 0x0020
#define APP_FOLDER_KEYS_SELECT 0x0040

/* k32.load_library_ex, one bit per check the data-load program makes (Q82RISK). */
#define APP_LOAD_DATA_ODD 0x0001
#define APP_LOAD_DATA_FREED 0x0002
#define APP_LOAD_DATA_PLAIN 0x0004
#define APP_LOAD_DATA_FILE_HANDLE 0x0008

/* k32.toolhelp: Toolhelp's process snapshot (ADR-232). */
#define APP_K32_TOOLHELP_SELF 0x0001
#define APP_K32_TOOLHELP_CHILD 0x0002
#define APP_K32_TOOLHELP_FROZEN 0x0004
#define APP_K32_TOOLHELP_SIZES 0x0008
#define APP_K32_TOOLHELP_END 0x0010
#define APP_K32_TOOLHELP_CLOSED 0x0020

/* gui.saved_bits_stale: saved bits a window under them made stale (ADR-107). */
#define APP_SAVED_BITS_STALE_SHOWN 0x0001
#define APP_SAVED_BITS_STALE_OWED 0x0002
#define APP_SAVED_BITS_STALE_KEPT 0x0004
#define APP_SAVED_BITS_STALE_PAINTED 0x0008
#define APP_SAVED_BITS_STALE_ERASED 0x0010
#define APP_SAVED_BITS_STALE_FRAME 0x0020
#define APP_SAVED_BITS_STALE_DESKTOP 0x0040
#define APP_SAVED_BITS_STALE_SWP 0x0080
#define APP_SAVED_BITS_STALE_SWP_HIDE 0x0100
#define APP_SAVED_BITS_STALE_GETDC 0x0200
#define APP_SAVED_BITS_STALE_MOVED 0x0400
#define APP_SAVED_BITS_STALE_ABOVE 0x0800
#define APP_SAVED_BITS_STALE_CARRIED 0x1000
#define APP_SAVED_BITS_STALE_REVERSED 0x2000

/* gui.saved_bits_controls: a control that draws itself at once under saved bits (ADR-107). */
#define APP_SAVED_BITS_CONTROLS_STATIC 0x0001
#define APP_SAVED_BITS_CONTROLS_BUTTON 0x0002
#define APP_SAVED_BITS_CONTROLS_LISTBOX 0x0004
#define APP_SAVED_BITS_CONTROLS_COMBOBOX 0x0008
#define APP_SAVED_BITS_CONTROLS_SCROLLBAR 0x0010
#define APP_SAVED_BITS_CONTROLS_EDIT 0x0020
#define APP_SAVED_BITS_CONTROLS_MEMO 0x0040

/* gui.raise_across: a window another process gives the foreground back to, repainted. */
#define APP_GUI_RAISE_ACTIVE 0x0001
#define APP_GUI_RAISE_REPAINTED 0x0002
#define APP_GUI_RAISE_ENDED 0x0004

/* gui.group_raise: a window's owner and owned ones, repainted as they come up with it. */
#define APP_GUI_GROUP_FIRST 0x0001
#define APP_GUI_GROUP_OTHER_OWNER 0x0002
#define APP_GUI_GROUP_OTHER_OWNED 0x0004
#define APP_GUI_GROUP_OWN_OWNER 0x0008
#define APP_GUI_GROUP_OWN_OWNED 0x0010
#define APP_GUI_GROUP_PLACED 0x0020
#define APP_GUI_GROUP_MOVED 0x0040
#define APP_GUI_GROUP_SHOWN 0x0080
#define APP_GUI_GROUP_SHOWN_PLACED 0x0100
#define APP_GUI_GROUP_HIDDEN 0x0200
#define APP_GUI_GROUP_UNTOUCHED 0x0400
#define APP_GUI_GROUP_PRESSED 0x0800
#define APP_GUI_GROUP_PRESSED_OTHERWISE 0x1000
#define APP_GUI_GROUP_PRESSED_DEEP 0x2000
#define APP_GUI_GROUP_PRESSED_APART 0x4000
#define APP_GUI_GROUP_PRESSED_BELOW 0x8000

/* gui.busy_activation: what a busy thread's windows are told of the foreground meanwhile. */
#define APP_GUI_BUSY_FIRST 0x0001
#define APP_GUI_BUSY_TOLD 0x0002
#define APP_GUI_BUSY_ACTIVE 0x0004
#define APP_GUI_BUSY_MANY_TOLD 0x0008
#define APP_GUI_BUSY_MANY_ACTIVE 0x0010
#define APP_GUI_BUSY_LEFT 0x0020

/* gui.late_focus: a window that answers its activation late leaves the focus where it is by then.
 */
#define APP_GUI_LATE_FOCUS_WINDOW 0x0001
#define APP_GUI_LATE_FOCUS_AGAIN 0x0002
#define APP_GUI_LATE_FOCUS_DIALOG 0x0004
#define APP_GUI_LATE_FOCUS_CONTROL 0x0008
#define APP_GUI_LATE_FOCUS_ASKED 0x0010
#define APP_GUI_LATE_FOCUS_KEPT 0x0020
#define APP_GUI_LATE_FOCUS_ONCE 0x0040
#define APP_GUI_LATE_FOCUS_TOOLBAR 0x0080
#define APP_GUI_LATE_FOCUS_GONE 0x0100
#define APP_GUI_LATE_FOCUS_DESTROYED 0x0200
#define APP_GUI_LATE_FOCUS_NONE 0x0400
#define APP_GUI_LATE_FOCUS_THREAD 0x0800
#define APP_GUI_LATE_FOCUS_PROCESS 0x1000
#define APP_GUI_LATE_FOCUS_FRONT 0x2000
#define APP_GUI_LATE_FOCUS_SHOWN 0x4000
#define APP_GUI_LATE_FOCUS_OWN 0x8000

/* gui.bar_shown: a control bar hidden and shown again as MFC lays its bars out. */
#define APP_GUI_BAR_FIRST 0x0001
#define APP_GUI_BAR_SHOWN 0x0002

/* gui.edit_hollow: an edit its parent answers with the hollow brush fills nothing. */
#define APP_GUI_HOLLOW_SINGLE 0x0001
#define APP_GUI_HOLLOW_MULTI 0x0002
#define APP_GUI_HOLLOW_BRUSH 0x0004
#define APP_GUI_HOLLOW_PRINTED 0x0008

/* gui.box_face: a box's face round a dozen controls, joined to fit a visible region. */
#define APP_GUI_BOX_FACE_ENDED 0x0001
#define APP_GUI_BOX_FACE_GAP 0x0002
#define APP_GUI_BOX_FACE_RIGHT 0x0004
#define APP_GUI_BOX_FACE_LEFT 0x0008

/* k32.console_origin and console.origin_window: how a process got its console (ADR-272). */
#define APP_ORIGIN_START 0x0001
#define APP_ORIGIN_SHARED 0x0002
#define APP_ORIGIN_OWN 0x0004
#define APP_ORIGIN_DETACHED 0x0008
#define APP_ORIGIN_FREED 0x0010
#define APP_ORIGIN_ALLOCATED 0x0020
#define APP_ORIGIN_STACK_BALANCE 0x0040

/* console.child_shown: a console program's console of its own, in its window (ADR-272). */
#define APP_CHILD_SHOWN_WINDOW 0x0001
#define APP_CHILD_SHOWN_KEPT 0x0002
#define APP_CHILD_SHOWN_HIDDEN 0x0004
#define APP_CHILD_SHOWN_STACK_BALANCE 0x0008
#define APP_CHILD_SHOWN_HANDED 0x0010

/* console.close: a console's window closed while its program runs (ADR-272). */
#define APP_CONSOLE_CLOSE_HEARD 0x0001
#define APP_CONSOLE_CLOSE_RUNS_ON 0x0002
#define APP_CONSOLE_CLOSE_STACK_BALANCE 0x0004

/* console.redraw: a console's new title told to a shell as a window's is (HSHELL_REDRAW). */
#define APP_CONSOLE_REDRAW_TOLD 0x0001
#define APP_CONSOLE_REDRAW_TITLE 0x0002
#define APP_CONSOLE_REDRAW_STACK_BALANCE 0x0004

/* k32.dos_console_parent: DOS programs run in a console program's console (ADR-273). */
#define APP_DOS_PARENT_COM 0x0001
#define APP_DOS_PARENT_MZ 0x0002
#define APP_DOS_PARENT_TITLE 0x0004
#define APP_DOS_PARENT_STACK_BALANCE 0x0008
#define APP_DOS_PARENT_HIGH_CODES 0x0010
#define APP_DOS_PARENT_MZ_NAMED_COM 0x0020
#define APP_DOS_PARENT_COM_NAMED_EXE 0x0040

/* k32.dos_screen_parent: a DOS program's screen in a console program's console (ADR-306). */
#define APP_DOS_SCREEN_RAN 0x0001
#define APP_DOS_SCREEN_MERGED 0x0002
#define APP_DOS_SCREEN_ATTRIBUTES 0x0004
#define APP_DOS_SCREEN_LINE 0x0008
#define APP_DOS_SCREEN_CURSOR 0x0010
#define APP_DOS_SCREEN_SHAPE 0x0020
#define APP_DOS_SCREEN_SIZE 0x0040
#define APP_DOS_SCREEN_AT_CURSOR 0x0080

/* k32.dos_keys: keys written into a console before its DOS program starts (ADR-309). */
#define APP_DOS_KEYS_RAN 0x0001

/* k32.dos_chars: DOS's character input, with keys typed ahead (ADR-310). */
#define APP_DOS_CHARS_RAN 0x0001

/* k32.dos_template: 0Ah's template keys over the line before, with keys typed ahead (ADR-332). */
#define APP_DOS_TEMPLATE_RAN 0x0001

/* k32.dos_run: a DOS program run from C:\DOS by its name, ended with 0 (ADR-311). */
#define APP_DOS_RUN_ENDED 0x0001

/* k32.dos_command: every step a list gave started and ended in its time (D2's runner's form). */
#define APP_DOS_COMMAND_STEPS 0x0001

/* k32.dos_known: DOS programs under names APPS.INF lists, each ended with 0 (ADR-319). */
#define APP_DOS_KNOWN_RAN 0x0001

/* k32.dos_session: a DOS program driven through its console, every step done (ADR-315). */
#define APP_DOS_SESSION_DONE 0x0001

/* gui.dos_close_aware: a DOS program that takes the close command, closed (ADR-311). */
#define APP_DOS_CLOSE_ENDED 0x0001
#define APP_DOS_CLOSE_WINDOW_GONE 0x0002
#define APP_DOS_CLOSE_ANSWERS 0x0004

/* gui.dos_child_title: "PARENT - CHILD" while a DOS program runs another, then the parent's. */
#define APP_DOS_TITLE_CHILD 0x0001
#define APP_DOS_TITLE_BACK 0x0002
#define APP_DOS_TITLE_FINISHED 0x0004
#define APP_DOS_TITLE_NESTED 0x0008
#define APP_DOS_TITLE_GIVEN 0x0010

/* gui.dos_bat_window: a batch file's window, titled by its name, until it is closed (ADR-328). */
#define APP_DOS_BAT_STARTED 0x0001
#define APP_DOS_BAT_TITLED 0x0002
#define APP_DOS_BAT_CLOSED 0x0004

/* gui.dos_bat_shell: ShellExecuteA starting batch files, by full and bare name, and a PIF. */
#define APP_DOS_SHELL_NAMED 0x0001
#define APP_DOS_SHELL_BARE 0x0002
#define APP_DOS_SHELL_PIF 0x0004

/* gui.dos_closing: the window while a close waits for its program's answer (ADR-320). */
#define APP_DOS_CLOSING_SAID 0x0001
#define APP_DOS_CLOSING_ENDED 0x0002
#define APP_DOS_CLOSING_TAKEN_BACK 0x0004
#define APP_DOS_CLOSING_RAN_ON 0x0008
#define APP_DOS_CLOSING_WAITED 0x0010
#define APP_DOS_CLOSING_LEFT_NONE 0x0020

/* gui.dos_refused_close: the question at the close of a program that takes none (ADR-320). */
#define APP_DOS_REFUSED_ASKED 0x0001
#define APP_DOS_REFUSED_BUTTONS 0x0002
#define APP_DOS_REFUSED_LINES 0x0004
#define APP_DOS_REFUSED_KEPT 0x0008
#define APP_DOS_REFUSED_ENDED 0x0010

/* gui.dos_terminated: the first key typed at a DOS program that has ended (ADR-320). */
#define APP_DOS_TERMINATED_CLICK 0x0001
#define APP_DOS_TERMINATED_TOLD 0x0002
#define APP_DOS_TERMINATED_BUTTON 0x0004
#define APP_DOS_TERMINATED_LINES 0x0008
#define APP_DOS_TERMINATED_ONCE 0x0010
#define APP_DOS_TERMINATED_CLOSED 0x0020

/* k32.dos_pif: DOS programs with PIFs, each ended with 0, and the PIFs that counted (ADR-321). */
#define APP_DOS_PIF_RAN 0x0001
#define APP_DOS_PIF_DELETED 0x0002

/* gui.dos_pif: the windows of DOS programs with PIFs (ADR-321). */
#define APP_DOS_PIF_WINDOW_CLOSES 0x0001
#define APP_DOS_PIF_WINDOW_TITLED 0x0002
#define APP_DOS_PIF_WINDOW_ASKED 0x0004
#define APP_DOS_PIF_WINDOW_UNASKED 0x0008

/* k32.dos_listed: DOS programs a list names, each started and ended with 0 (ADR-319). */
#define APP_DOS_LISTED_RAN 0x0001

/* gui.dos_edit_known: Windows 95's EDIT under Windows 95's own APPS.INF (ADR-319, ADR-320). */
#define APP_DOS_EDIT_KNOWN_TITLED 0x0001
#define APP_DOS_EDIT_KNOWN_EXITED 0x0002
#define APP_DOS_EDIT_KNOWN_CLOSED 0x0004

/* gui.dos_closed_active: the foreground after a finished DOS window is closed (ADR-322). */
#define APP_DOS_CLOSED_FRONT 0x0001
#define APP_DOS_CLOSED_SPOOF 0x0002
#define APP_DOS_CLOSED_GONE 0x0004
#define APP_DOS_CLOSED_ACTIVE 0x0008
#define APP_DOS_CLOSED_KEYS 0x0010
#define APP_DOS_CLOSED_CAPTURED 0x0020
#define APP_DOS_CLOSED_SHARED 0x0040

/* k32.console_raw: a console's raw keys, apart from its input (ADR-308). */
#define APP_CONSOLE_RAW_NOT_INPUT 0x0001
#define APP_CONSOLE_RAW_TAKEN 0x0002
#define APP_CONSOLE_RAW_VIEWER_ONLY 0x0004
#define APP_CONSOLE_RAW_APART 0x0008
#define APP_CONSOLE_RAW_GIVEN_BACK 0x0010
#define APP_CONSOLE_RAW_HOST_WORD 0x0020
#define APP_CONSOLE_RAW_HOST_LEFT 0x0040

/* k32.dos_files: FILES.COM's bits, DOS's file functions from V86 (ADR-277). */
#define APP_DOS_FILES_CREATE 0x0001
#define APP_DOS_FILES_READ_BACK 0x0002
#define APP_DOS_FILES_DUPLICATE 0x0004
#define APP_DOS_FILES_READ_ONLY 0x0008
#define APP_DOS_FILES_SIZE_DATE 0x0010
#define APP_DOS_FILES_ATTRIBUTES 0x0020
#define APP_DOS_FILES_RENAME 0x0040
#define APP_DOS_FILES_DELETE 0x0080

/*
 * gui.w16_run: a program from C: run to its end by the runner, with the code STDIN.TXT names, and
 * each key STDIN.TXT gives typed into a window that then went, none of them on the taskbar, and
 * each text that it names in one of them.
 */
#define APP_W16_RUN_STARTED 0x0001
#define APP_W16_RUN_ENDED 0x0002
#define APP_W16_RUN_CODE 0x0004
#define APP_W16_RUN_KEYS 0x0008
#define APP_W16_RUN_UNLISTED 0x0010
#define APP_W16_RUN_TEXT 0x0020

/*
 * gui.w16_extract_icon: a 16-bit module's icons taken from its file, as a
 * shell takes them (ADR-515).
 */
#define APP_W16_EXTRACT_COUNT 0x0001
#define APP_W16_EXTRACT_PLACES 0x0002
#define APP_W16_EXTRACT_NUMBERED 0x0004
#define APP_W16_EXTRACT_BOTH 0x0008
#define APP_W16_EXTRACT_FILE_INFO 0x0010
#define APP_W16_EXTRACT_NONE 0x0020

/*
 * gui.w16_menu_edge: the frame 16-bit Solitaire makes, a menu bar and a client
 * edge, as Windows 95 lays it out and draws it (ADR-516).
 */
#define APP_W16_MENU_EDGE_CLIENT 0x0001
#define APP_W16_MENU_EDGE_HIT 0x0002
#define APP_W16_MENU_EDGE_CORNER 0x0004
#define APP_W16_MENU_EDGE_BARE 0x0008

/* gui.w16_watch: an installer from C: watched to its box and its end (ADR-283). */
#define APP_W16_WATCH_STARTED 0x0001
#define APP_W16_WATCH_DIALOG 0x0002
#define APP_W16_WATCH_PROGRESS 0x0004
#define APP_W16_WATCH_UNPACKED 0x0008
#define APP_W16_WATCH_BOX 0x0010
#define APP_W16_WATCH_ANSWERED 0x0020
#define APP_W16_WATCH_ENDED 0x0040

/*
 * gui.w16_game's watcher (app_w16_game.c): a 16-bit game played a little, and
 * the screen holding a picture of Windows 95's where STDIN.TXT names one.
 */
#define APP_W16_GAME_STARTED 0x0001
#define APP_W16_GAME_WINDOW 0x0002
#define APP_W16_GAME_CLICKED 0x0004
#define APP_W16_GAME_ABOUT 0x0008
#define APP_W16_GAME_ENDED 0x0010
#define APP_W16_GAME_KEPT 0x0020
#define APP_W16_GAME_HELD 0x0040

/* gui.write_readme: a Write file handed to WordPad by WRITE.EXE (local). */
#define APP_WRITE_WATCH_STARTED 0x0001
#define APP_WRITE_WATCH_HANDED 0x0002
#define APP_WRITE_WATCH_TITLE 0x0004
#define APP_WRITE_WATCH_TEXT 0x0008
#define APP_WRITE_WATCH_CLOSED 0x0010

/* gui.acrobat_setup: M1, Acrobat Reader 3.01's install held to W1's (local). */
#define APP_INSTALL_STARTED 0x0001
#define APP_INSTALL_BOXES 0x0002
#define APP_INSTALL_README 0x0004
#define APP_INSTALL_ENDED 0x0008
#define APP_INSTALL_FILES 0x0010
#define APP_INSTALL_KEYS 0x0020
#define APP_INSTALL_VALUES 0x0040
#define APP_INSTALL_LINKS 0x0080
#define APP_INSTALL_SAME 0x0100
#define APP_INSTALL_EMPTY 0x0200

/* gui.w16_isdel: a 16-bit deleter from C: watched through its list, its timer and its end. */
#define APP_W16_ISDEL_STARTED 0x0001
#define APP_W16_ISDEL_WINDOW 0x0002
#define APP_W16_ISDEL_ANSWERED 0x0004
#define APP_W16_ISDEL_DELETED 0x0008
#define APP_W16_ISDEL_LIST_GONE 0x0010
#define APP_W16_ISDEL_DONE 0x0020
#define APP_W16_ISDEL_TIMED 0x0040
#define APP_W16_ISDEL_ENDED 0x0080

/* k32.dos_dirs: DIRS.COM's bits, DOS's directories, searches and clock from V86 (ADR-277). */
#define APP_DOS_DIRS_DIRECTORY 0x0001
#define APP_DOS_DIRS_RELATIVE 0x0002
#define APP_DOS_DIRS_SEARCH 0x0004
#define APP_DOS_DIRS_DTA 0x0008
#define APP_DOS_DIRS_TEMPORARY 0x0010
#define APP_DOS_DIRS_DRIVE 0x0020
#define APP_DOS_DIRS_CLOCK 0x0040
#define APP_DOS_DIRS_REMOVE 0x0080

/* gui.dos_finished: a DOS program's own window, "Finished" until it is closed (ADR-273). */
#define APP_DOS_FINISHED_PLAIN 0x0001
#define APP_DOS_FINISHED_NEW_CONSOLE 0x0002
#define APP_DOS_FINISHED_DETACHED 0x0004
#define APP_DOS_FINISHED_HIDDEN 0x0008
#define APP_DOS_FINISHED_SHELL 0x0010
#define APP_DOS_FINISHED_STACK_BALANCE 0x0020
#define APP_DOS_FINISHED_MZ 0x0040
#define APP_DOS_FINISHED_UNSEEN 0x0080

/* gui.dos_cascade: where a DOS program's window is put, start after start (D2). */
#define APP_DOS_CASCADE_STARTED 0x0001
#define APP_DOS_CASCADE_PLACED 0x0002
#define APP_DOS_CASCADE_SIZED 0x0004
#define APP_DOS_CASCADE_STACK_BALANCE 0x0008

/* gui.dos_rows: a DOS program's window as the program changes its text's size (ADR-343). */
#define APP_DOS_ROWS_STARTED 0x0001
#define APP_DOS_ROWS_SIZED 0x0002
#define APP_DOS_ROWS_DRAWN 0x0004
#define APP_DOS_ROWS_ENDED 0x0008
#define APP_DOS_ROWS_STACK_BALANCE 0x0010

/* gui.dos_view: a DOS program's picture on the whole screen (ADR-360). */
#define APP_DOS_VIEW_SHOWN 0x0001
#define APP_DOS_VIEW_DRAWN 0x0002
#define APP_DOS_VIEW_CONSOLE 0x0004
#define APP_DOS_VIEW_COLOURS 0x0008
#define APP_DOS_VIEW_MOVED 0x0010
#define APP_DOS_VIEW_MOUSE 0x0020
#define APP_DOS_VIEW_AWAY 0x0040
#define APP_DOS_VIEW_TEXT 0x0080
#define APP_DOS_VIEW_ENDED 0x0100
#define APP_DOS_VIEW_STACK_BALANCE 0x0200

/* gui.dos_view_large: VESA's pictures there, and one drawn both ways (ADR-361). */
#define APP_DOS_VIEW_LARGE_600 0x0001
#define APP_DOS_VIEW_LARGE_768 0x0002
#define APP_DOS_VIEW_LARGE_BOTH 0x0004
#define APP_DOS_VIEW_LARGE_TEXT 0x0008
#define APP_DOS_VIEW_LARGE_STACK_BALANCE 0x0010

/* gui.dos_view_planes: 16 colours there, and a program's own mode of 256 (ADR-364). */
#define APP_DOS_VIEW_PLANES_200 0x0001
#define APP_DOS_VIEW_PLANES_480 0x0002
#define APP_DOS_VIEW_PLANES_OWN 0x0004
#define APP_DOS_VIEW_PLANES_TEXT 0x0008
#define APP_DOS_VIEW_PLANES_STACK_BALANCE 0x0010
#define APP_DOS_VIEW_PLANES_CGA 0x0020

/* gui.dos_letters: text in a graphics mode (ADR-366). */
#define APP_DOS_LETTERS_DRAWN 0x0001
#define APP_DOS_LETTERS_TEXT 0x0002
#define APP_DOS_LETTERS_STACK_BALANCE 0x0004

/* gui.dos_window: a DOS program's picture in a window, and what is left there (ADR-362). */
#define APP_DOS_WINDOW_FRAMED 0x0001
#define APP_DOS_WINDOW_SCROLLED 0x0002
#define APP_DOS_WINDOW_MOUSE 0x0004
#define APP_DOS_WINDOW_WHOLE 0x0008
#define APP_DOS_WINDOW_FITS 0x0010
#define APP_DOS_WINDOW_TEXT 0x0020
#define APP_DOS_WINDOW_FINISHED 0x0040
#define APP_DOS_WINDOW_SAID 0x0080
#define APP_DOS_WINDOW_CLOSED 0x0100
#define APP_DOS_WINDOW_STACK_BALANCE 0x0200
#define APP_DOS_WINDOW_ASKED 0x0400

/* gui.dos_window_words: the window of a picture that only the whole screen shows (ADR-362). */
#define APP_DOS_WINDOW_WORDS_SHOWN 0x0001
#define APP_DOS_WINDOW_WORDS_WHOLE 0x0002
#define APP_DOS_WINDOW_WORDS_TEXT 0x0004
#define APP_DOS_WINDOW_WORDS_STACK_BALANCE 0x0008

/* k32.dos_endings: what a DOS program left on its screen, each ended with its code (ADR-320). */
#define APP_DOS_ENDINGS_RAN 0x0001

/* gui.dos_endings: the window when its program ends, by what the screen holds (ADR-320). */
#define APP_DOS_ENDINGS_WINDOW_LINES 0x0001
#define APP_DOS_ENDINGS_WINDOW_TELETYPE 0x0002
#define APP_DOS_ENDINGS_WINDOW_HANDLE_2 0x0004
#define APP_DOS_ENDINGS_WINDOW_BLUE 0x0008
#define APP_DOS_ENDINGS_WINDOW_ONE_CELL 0x0010
#define APP_DOS_ENDINGS_WINDOW_NULS 0x0020
#define APP_DOS_ENDINGS_WINDOW_MODE_SET 0x0040
#define APP_DOS_ENDINGS_WINDOW_SCROLLED 0x0080
#define APP_DOS_ENDINGS_WINDOW_BLANKED_LOW 0x0100
#define APP_DOS_ENDINGS_WINDOW_BLANKED 0x0200
#define APP_DOS_ENDINGS_WINDOW_CURSOR 0x0400
#define APP_DOS_ENDINGS_WINDOW_NOTHING 0x0800
#define APP_DOS_ENDINGS_WINDOW_BRIGHT 0x1000
#define APP_DOS_ENDINGS_WINDOW_BLACK 0x2000
#define APP_DOS_ENDINGS_WINDOW_REVERSE 0x4000
#define APP_DOS_ENDINGS_WINDOW_ASKED 0x8000

/* gui.dos_known: a known DOS program's window, titled as APPS.INF says (ADR-319). */
#define APP_DOS_KNOWN_WINDOW_TITLED 0x0001
#define APP_DOS_KNOWN_WINDOW_ALONE 0x0002
#define APP_DOS_KNOWN_WINDOW_RETITLED 0x0004
#define APP_DOS_KNOWN_WINDOW_NAME_RETITLED 0x0008
#define APP_DOS_KNOWN_WINDOW_STACK_BALANCE 0x0010
#define APP_DOS_KNOWN_WINDOW_EMPTIED 0x0020

/* gui.dos_redirect: standard handles given to DOS programs (ADR-273). */
#define APP_DOS_REDIRECT_MZ 0x0001
#define APP_DOS_REDIRECT_COM 0x0002
#define APP_DOS_REDIRECT_STACK_BALANCE 0x0004
#define APP_DOS_REDIRECT_CHAR 0x0008
#define APP_DOS_REDIRECT_PATH 0x0010

/* gui.list_heights: a list box cut to whole rows, or not. */
#define APP_GUI_LIST_HEIGHTS_PLAIN 0x0001
#define APP_GUI_LIST_HEIGHTS_VARIABLE 0x0002
#define APP_GUI_LIST_HEIGHTS_WANTED 0x0004

/* gui.many_dcs: hundreds of DCs at once, and of the states SaveDC keeps. */
#define APP_GUI_MANY_DCS_MEMORY 0x0001
#define APP_GUI_MANY_DCS_WINDOW 0x0002
#define APP_GUI_MANY_DCS_SELECT 0x0004
#define APP_GUI_MANY_DCS_LEVELS 0x0008
#define APP_GUI_MANY_DCS_DELETED 0x0010

/* gui.mapped_copy: copies out of a DC that is scaled and turned round. */
#define APP_GUI_MAPPED_COPY_PICTURE 0x0001
#define APP_GUI_MAPPED_COPY_SOURCE 0x0002
#define APP_GUI_MAPPED_COPY_ACROSS 0x0004

/* user.enum_props, one bit per check of what a window's properties are told as. */
#define APP_USER_ENUM_PROPS_NONE 0x0001
#define APP_USER_ENUM_PROPS_EACH 0x0002
#define APP_USER_ENUM_PROPS_STOP 0x0004
#define APP_USER_ENUM_PROPS_REMOVED 0x0008
#define APP_USER_ENUM_PROPS_STACK_BALANCE 0x0010
#define APP_USER_ENUM_PROPS_DESKTOP 0x0020

/* user.runtime_calls: USER32's calls that Visual Basic's runtimes import. */
#define APP_USER_RUNTIME_ALPHA 0x0001
#define APP_USER_RUNTIME_ASCII 0x0002
#define APP_USER_RUNTIME_TABLE 0x0004
#define APP_USER_RUNTIME_CLASS 0x0008
#define APP_USER_RUNTIME_STACK_BALANCE 0x0010

/* gui.runtime_draw: GDI32's calls that Visual Basic's runtimes import. */
#define APP_GUI_RUNTIME_DRAW_PIXEL 0x0001
#define APP_GUI_RUNTIME_DRAW_STACK_BALANCE 0x0002
#define APP_GUI_RUNTIME_DRAW_REGION 0x0004
#define APP_GUI_RUNTIME_DRAW_PATH_ORDER 0x0008
#define APP_GUI_RUNTIME_DRAW_PATH_FIGURES 0x0010
#define APP_GUI_RUNTIME_DRAW_PATH_LEFT_OUT 0x0020
#define APP_GUI_RUNTIME_DRAW_PATH_GROWN 0x0040
#define APP_GUI_RUNTIME_DRAW_PATH_CLIP 0x0080
#define APP_GUI_RUNTIME_DRAW_PATH_KEPT 0x0100
#define APP_GUI_RUNTIME_DRAW_PATH_WIDENED 0x0200

/* gui.box_layout: message boxes laid out as Windows 95's with the same words. */
#define APP_GUI_BOX_LAYOUT_PLAIN 0x0001
#define APP_GUI_BOX_LAYOUT_BUTTONS 0x0002
#define APP_GUI_BOX_LAYOUT_ICON 0x0004
#define APP_GUI_BOX_LAYOUT_BROKEN 0x0008
#define APP_GUI_BOX_LAYOUT_CAPTION 0x0010

/* gui.box_answers: what answers a box with OK alone (Q119BOX plain). */
#define APP_GUI_BOX_ANSWERS_POSTED_OK_STAYS 0x0001
#define APP_GUI_BOX_ANSWERS_POSTED_OK 0x0002
#define APP_GUI_BOX_ANSWERS_POSTED_CANCEL 0x0004
#define APP_GUI_BOX_ANSWERS_CLICK 0x0008
#define APP_GUI_BOX_ANSWERS_SPACE 0x0010
#define APP_GUI_BOX_ANSWERS_ENTER 0x0020
#define APP_GUI_BOX_ANSWERS_ENTER_UNFOCUSED 0x0040
#define APP_GUI_BOX_ANSWERS_ESCAPE 0x0080
#define APP_GUI_BOX_ANSWERS_CLOSE 0x0100
#define APP_GUI_BOX_ANSWERS_WIDTH 0x0200

/* gui.box_indirect: MessageBoxIndirectA's words, help and refusals (Q119BOX). */
#define APP_GUI_BOX_INDIRECT_WORDS 0x0001
#define APP_GUI_BOX_INDIRECT_CALLBACK 0x0002
#define APP_GUI_BOX_INDIRECT_OWNER 0x0004
#define APP_GUI_BOX_INDIRECT_REFUSED 0x0008

/* gui.held_dc: a window's DC goes with the window that changes while it is held. */
#define APP_GUI_HELD_DC_BEFORE_SHOWN 0x0001
#define APP_GUI_HELD_DC_MOVED 0x0002
#define APP_GUI_HELD_DC_SIZED 0x0004
#define APP_GUI_HELD_DC_FRAMED 0x0008
#define APP_GUI_HELD_DC_PARENT_MOVED 0x0010
#define APP_GUI_HELD_DC_GIVEN 0x0020
#define APP_GUI_HELD_DC_PAINT_MOVED 0x0040
#define APP_GUI_HELD_DC_LEFT_OUT 0x0080

/* gui.own_dc: the DC a window has for life, and the one a class's windows share. */
#define APP_GUI_OWN_DC_KEPT 0x0001
#define APP_GUI_OWN_DC_OTHERS 0x0002
#define APP_GUI_OWN_DC_GONE 0x0004
#define APP_GUI_OWN_DC_PAINTS 0x0008
#define APP_GUI_OWN_DC_RESTORES 0x0010
#define APP_GUI_OWN_DC_SCALES 0x0020
#define APP_GUI_OWN_DC_SHARED 0x0040
#define APP_GUI_OWN_DC_FLAGS 0x0080

/* gui.given_dc: buttons and statics that WM_PAINT gives a DC to draw through. */
#define APP_GUI_GIVEN_DC_PUSH 0x0001
#define APP_GUI_GIVEN_DC_CHECK 0x0002
#define APP_GUI_GIVEN_DC_GROUP 0x0004
#define APP_GUI_GIVEN_DC_STATIC 0x0008
#define APP_GUI_GIVEN_DC_CLIPPED 0x0010
#define APP_GUI_GIVEN_DC_WRAPPED 0x0020

/* gui.empty_bar: a menu bar with nothing in it, its first item and its last. */
#define APP_GUI_EMPTY_BAR_MADE 0x0001
#define APP_GUI_EMPTY_BAR_SET 0x0002
#define APP_GUI_EMPTY_BAR_WAITS 0x0004
#define APP_GUI_EMPTY_BAR_FILLED 0x0008
#define APP_GUI_EMPTY_BAR_EMPTIED 0x0010

/* gui.frame_styles: every pair of styles' frame, on each kind of window. */
#define APP_GUI_FRAME_STYLES_POPUP 0x0001
#define APP_GUI_FRAME_STYLES_GIVEN 0x0002
#define APP_GUI_FRAME_STYLES_CHILD 0x0004
#define APP_GUI_FRAME_STYLES_OVERLAPPED 0x0008

/* gui.many_classes: thousands of window classes, and hundreds more in other programs. */
#define APP_GUI_MANY_CLASSES_REGISTERED 0x0001
#define APP_GUI_MANY_CLASSES_FOUND 0x0002
#define APP_GUI_MANY_CLASSES_WINDOWS 0x0004
#define APP_GUI_MANY_CLASSES_GONE 0x0008
#define APP_GUI_MANY_CLASSES_PROGRAMS 0x0010
#define APP_GUI_MANY_CLASSES_KEPT 0x0020

#endif /* _APP_CHECKS_H_ */
