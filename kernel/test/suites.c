/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "suites.h"

#include <stdbool.h>
#include <stdint.h>

#include "abi.h"
#include "app_checks.h"
#include "app_load.h"
#include "atoms.h"
#include "boot_memory.h"
#include "component.h"
#include "component_boot.h"
#include "component_suites.h"
#include "console.h"
#include "cpu.h"
#include "cpu_tsc.h"
#include "cpu_vme.h"
#include "exports.h"
#include "file_object.h"
#include "fm.h"
#include "format.h"
#include "frames.h"
#include "gdt.h"
#include "idt.h"
#include "init.h"
#include "init_services.h"
#include "ioport.h"
#include "irq.h"
#include "k32_image.h"
#include "kernel32.h"
#include "kernel_context.h"
#include "kernel_stacks.h"
#include "libk.h"
#include "low.h"
#include "modules.h"
#include "net_client.h"
#include "paging.h"
#include "panic.h"
#include "phys.h"
#include "physmap.h"
#include "pic.h"
#include "pit.h"
#include "process.h"
#include "process_env.h"
#include "process_report.h"
#include "process_spawn.h"
#include "qemu_test.h"
#include "regions.h"
#include "rtc.h"
#include "scheduler.h"
#include "sections.h"
#include "serial.h"
#include "shared_objects.h"
#include "shared_views.h"
#include "socket_pending.h"
#include "sockets.h"
#include "sound_buffers.h"
#include "syscall.h"
#include "system_dlls.h"
#include "system_sounds.h"
#include "thread.h"
#include "user_startup.h"
#include "volume.h"
#include "wave.h"

#ifdef CONFIG_GUI
#include "gfx_suites.h"
#include "input_ring.h"
#include "input_suites.h"
#include "input_system.h"

#ifdef CONFIG_GUI
#include "display.h"
#include "served.h"
#include "user32.h"
#endif
#endif

#define EXCEPTION_SUITE "boot.exception"

#define FAULT_SUITE "boot.fault"

#define IRQ_DISPATCH_SUITE "irq.dispatch"
#define IRQ_SAVE_SUITE "irq.save"
#define IRQ_UNREGISTERED_SUITE "irq.unregistered"
#define PAGE_FAULT_NULL_SUITE "mm.page_fault_null"
#define PAGE_FAULT_RESERVED_SUITE "mm.page_fault_reserved"
#define KERNEL_STACK_GUARD_SUITE "mm.kstack_guard"
#define CONTEXT_SWITCH_SUITE "thread.context_switch"

#define INPUT_MODULE_SUITE "boot.input_module"

#define PHYS_SUITE "mm.phys"

#define PHYS_HIGH_SUITE "mm.phys_high"
#define RAM_CAP_SUITE "mm.ram_cap"
#define CPU_VME_SUITE "cpu.vme_off"
#define PAGING_SUITE "mm.paging"

#define MANY_MODULES_SUITE "boot.many_modules"

/* Every module copied into the catalog, and found there by name. */
#define BOOT_OBJECTS_SUITE "boot.objects"

/* The same boot objects loaded, freed and loaded again. */
#define BOOT_OBJECT_REUSE_SUITE "boot.object_reuse"

/* More than twice, so that a second load that only worked by luck shows. */
#define REUSE_CYCLES 3

/* Where every VC++ 2.0 DLL is linked. */
#define DLL_PREFERRED_BASE 0x10000000U

#define ALLOCATION_GRANULARITY 0x10000U

#define PE_PARSE_SUITE "pe.parse"

#define PE_MAP_SUITE "pe.map"

#define PE_IMPORTS_SUITE "pe.imports"

#define PE_HISTORICAL_IMPORTS_SUITE "pe.historical_imports"

#define WIN32_THREAD_SUITE "win32.thread"

#define K32_EXIT_PROCESS_SUITE "k32.exitprocess"

#define K32_WRITE_FILE_SUITE "k32.writefile"

#define K32_READ_FILE_SUITE "k32.readfile"

#define K32_METADATA_SUITE "k32.metadata"

#define K32_NLS_SUITE "k32.nls"

#define K32_HANDLES_SUITE "k32.handles"

#define K32_WIDECHAR_SUITE "k32.widechar"

#define K32_VIRTUAL_ALLOC_SUITE "k32.virtualalloc"

#define K32_VPROTECT_SUITE "k32.vprotect"

#define K32_SYSINFO_SUITE "k32.sysinfo"

#define K32_SEH_SUITE "k32.seh"
#define K32_SEH_DISPATCH_SUITE "k32.seh_dispatch"
#define K32_SEH_UNWIND_SUITE "k32.seh_unwind"
#define K32_SEH_CONTINUE_SUITE "k32.seh_continue"
#define K32_SEH_TOP_SUITE "k32.seh_top"
#define PROCESS_FAULT_SEH_SUITE "process.fault_seh"
#define PROCESS_LDT_SUITE "process.ldt"
#define PROCESS_LDT_FAULT_SUITE "process.ldt_fault"
#define DLL_WINSPOOL_SUITE "dll.winspool"
#define DLL_WINSPOOL_STUBS_SUITE "dll.winspool_stubs"
#define DLL_NOT_INSTALLED_SUITE "dll.not_installed"
#define DLL_VERSION_INFO_SUITE "dll.version_info"
#define DLL_VERSION_W95_SUITE "dll.version_w95"
#define DLL_VERSION_FIND_SUITE "dll.version_find"
#define OLE_INIT_SUITE "ole.init"
#define OLE_SHELL_LINK_SUITE "ole.shell_link"
#define OLE_GUIDS_SUITE "ole.guids"
#define OLE_WORDPAD_SUITE "ole.wordpad"
#define OLE_CLASSES_SUITE "ole.classes"
#define OLE_MEMORY_SUITE "ole.memory"
#define OLE_DATA_SUITE "ole.data"
#define OLE_STORAGE_SUITE "ole.storage"
#define OLE_OBJECTS_SUITE "ole.objects"
#define OLE_DRAG_SUITE "ole.drag"
#define OLE_AUTOMATION_SUITE "ole.automation"
#define OLE_DIALOGS_SUITE "ole.dialogs"

#define K32_SYSCALL_SUITE "k32.syscall"
#define K32_RING3_SUITE "k32.ring3"

/* TG15: the environment lookups, over a block the program owns. */
#define K32_ENVIRONMENT_SUITE "k32.environment"
#define K32_HEAP_SUITE "k32.heap"
#define K32_GLOBAL_SUITE "k32.global"
#define K32_LSTR_SUITE "k32.lstr"
#define K32_W95STUBS_SUITE "k32.w95stubs"
#define ADVAPI32_W95STUBS_SUITE "advapi32.w95stubs"
#define K32_PERFCOUNTER_SUITE "k32.perfcounter"
#define K32_PERFCOUNTER_TSC_SUITE "k32.perfcounter_tsc"
#define K32_SYSTEM_LOCALES_SUITE "k32.system_locales"
#define K32_SUSPEND_SUITE "k32.suspend"
#define K32_MULDIV_SUITE "k32.muldiv"
#define K32_BADPTR_SUITE "k32.badptr"
#define K32_PRIVHEAP_SUITE "k32.privheap"
#define K32_PROCSETUP_SUITE "k32.procsetup"
#define K32_SYSMISC_SUITE "k32.sysmisc"
#define K32_EVENTS_SUITE "k32.events"
#define K32_TOOLHELP_SUITE "k32.toolhelp"
#define K32_MAPPING_SUITE "k32.mapping"
#define K32_STACK_SUITE "k32.stack"
#define K32_ATOMS_SUITE "k32.atoms"
#define K32_ORDINALS_SUITE "k32.ordinals"
#define K32_THUNKS_SUITE "k32.thunks"
#define K32_SELECTORS_SUITE "k32.selectors"
#define ADVAPI32_REGISTRY_SUITE "advapi32.registry"
#define K32_MAPPING_SHARED_SUITE "k32.mapping_shared"
#define K32_SYSTIME_SUITE "k32.systime"
#define K32_NLSMORE_SUITE "k32.nlsmore"
#define K32_WORDPAD_SUITE "k32.wordpad"
#define K32_FILES2_SUITE "k32.files2"
#define K32_CONSOLE_SUITE "k32.console"
#define K32_CONSOLE_INPUT_SUITE "k32.console_input"
#define K32_CONSOLE_LIFE_SUITE "k32.console_life"
#define K32_CONSOLE_CTRL_SUITE "k32.console_ctrl"
#define K32_CONSOLE_ORIGIN_SUITE "k32.console_origin"
#define CONSOLE_SHOWN_SUITE "console.shown"
#define CONSOLE_SHOWN_INPUT_SUITE "console.shown_input"
#define CONSOLE_VIEW_SUITE "console.view"
#define CONSOLE_ORIGIN_WINDOW_SUITE "console.origin_window"
#define CONSOLE_CHILD_SHOWN_SUITE "console.child_shown"
#define CONSOLE_CLOSE_SUITE "console.close"
#define CONSOLE_REDRAW_SUITE "console.redraw"
#define GUI_DOS_FINISHED_SUITE "gui.dos_finished"
#define GUI_DOS_CASCADE_SUITE "gui.dos_cascade"
#define GUI_DOS_ROWS_SUITE "gui.dos_rows"
#define GUI_DOS_VIEW_SUITE "gui.dos_view"
#define GUI_DOS_VIEW_LARGE_SUITE "gui.dos_view_large"
#define GUI_DOS_VIEW_PLANES_SUITE "gui.dos_view_planes"
#define GUI_DOS_LETTERS_SUITE "gui.dos_letters"
#define GUI_DOS_WINDOW_SUITE "gui.dos_window"
#define GUI_DOS_WINDOW_WORDS_SUITE "gui.dos_window_words"
#define GUI_DOS_KNOWN_SUITE "gui.dos_known"
#define GUI_DOS_ENDINGS_SUITE "gui.dos_endings"
#define GUI_DOS_REDIRECT_SUITE "gui.dos_redirect"
#define GUI_KEYBD_WAKE_SUITE "gui.keybd_wake"
#define GUI_WORK_AREA_SUITE "gui.work_area"
#define GUI_TASKBAR_SUITE "gui.taskbar"
#define GUI_TOPMOST_SUITE "gui.topmost"
#define GUI_MINIMIZE_SUITE "gui.minimize"
#define GUI_VM_PM16_SUITE "gui.vm_pm16"
#define GUI_EXTRACT_ICON_SUITE "gui.extract_icon"
#define DLL_SYSTEM_ORDINALS_SUITE "dll.system_ordinals"
#define USER_SEND_THREADS_SUITE "user.send_threads"
#define USER_THREAD_QUEUES_SUITE "user.thread_queues"
#define USER_MSGWAIT_SEND_SUITE "user.msgwait_send"
#define USER_BROADCAST_SUITE "user.broadcast"
#define GUI_DEFAULT_PLACE_SUITE "gui.default_place"
#define GUI_OWN_FRAME_SUITE "gui.own_frame"
#define GUI_SAVED_BITS_STALE_SUITE "gui.saved_bits_stale"
#define GUI_SAVED_BITS_CONTROLS_SUITE "gui.saved_bits_controls"
#define GUI_FIND_WINDOW_EX_SUITE "gui.find_window_ex"
#define GUI_SHELL_FOLDERS_SUITE "gui.shell_folders"
#define GUI_FILE_BOX_SUITE "gui.file_box"
#define SHELL_BIN_VERBS_SUITE "shell.bin_verbs"
#define SHELL_COPY_SELF_SUITE "shell.copy_self"
#define SHELL_APP_PATHS_SUITE "shell.app_paths"
#define GUI_FULL_SCREEN_SUITE "gui.full_screen"
#define SHELL_LINK_ICON_SUITE "shell.link_icon"
#define GUI_FOLDER_OPEN_SUITE "gui.folder_open"
#define GUI_FOLDER_VIEWS_SUITE "gui.folder_views"
#define GUI_FOLDER_STREAMS_SUITE "gui.folder_streams"
#define GUI_FOLDER_BARS_SUITE "gui.folder_bars"
#define GUI_FOLDER_FILES_SUITE "gui.folder_files"
#define GUI_FOLDER_REFRESH_SUITE "gui.folder_refresh"
#define GUI_RECYCLE_WINDOW_SUITE "gui.recycle_window"
#define GUI_PROGMAN_SUITE "gui.progman"
#define GUI_CLOSE_WINDOW_SUITE "gui.close_window"
#define GUI_ACTIVATION_SUITE "gui.activation"
#define GUI_SHELL_HOOK_SUITE "gui.shell_hook"
#define USER_COPYDATA_SUITE "user.copydata"
#define USER_W95STUBS_SUITE "user.w95stubs"
#define GUI_PALETTE_USE_SUITE "gui.palette_use"
#define GUI_ICON_FILES_SUITE "gui.icon_files"
#define GUI_CURSOR_GONE_SUITE "gui.cursor_gone"
#define GUI_EXCLUSIVE_SCREEN_SUITE "gui.exclusive_screen"
#define GUI_EXCLUSIVE_BOX_SUITE "gui.exclusive_box"
#define GUI_EXCLUSIVE_BOX_GONE_SUITE "gui.exclusive_box_gone"
#define GUI_EXCLUSIVE_INDEX_SUITE "gui.exclusive_index"
#define GUI_EXCLUSIVE_RECOLOUR_SUITE "gui.exclusive_recolour"
#define GUI_EXCLUSIVE_CHILD_SUITE "gui.exclusive_child"
#define GUI_EXCLUSIVE_OWN_SUITE "gui.exclusive_own"
#define GUI_EXCLUSIVE_WINDOWS_SUITE "gui.exclusive_windows"
#define GUI_EXCLUSIVE_NESTED_SUITE "gui.exclusive_nested"
#define GUI_EXCLUSIVE_END_SUITE "gui.exclusive_end"
#define GUI_EXCLUSIVE_CRASH_SUITE "gui.exclusive_crash"
#define GUI_SUSPEND_SEND_SUITE "gui.suspend_send"
#define GUI_CARRY_STRINGS_SUITE "gui.carry_strings"
#define USER_WINDOW_TEXT_SUITE "user.window_text"
#define USER_DIALOG_LONG_TEXT_SUITE "user.dialog_long_text"
#define GUI_DDE_CARRY_SUITE "gui.dde_carry"
#define GUI_DDE_PAIR_SUITE "gui.dde_pair"
#define GUI_METAFILE_PLAY_SUITE "gui.metafile_play"
#define GUI_VIEWS_SCROLL_SUITE "gui.views_scroll"
#define GUI_VIEWS_MODES_SUITE "gui.views_modes"
#define GUI_VIEWS_HEADER_SUITE "gui.views_header"
#define GUI_VIEWS_DETAILS_SUITE "gui.views_details"
#define GUI_VIEWS_LABEL_SUITE "gui.views_label"
#define GUI_VIEWS_SELECT_SUITE "gui.views_select"
#define GUI_VIEWS_ARRANGE_SUITE "gui.views_arrange"
#define GUI_VIEWS_THREADS_SUITE "gui.views_threads"
#define GUI_VIEWS_STATUS_SUITE "gui.views_status"
#define GUI_VIEWS_STATUS_SIZED_SUITE "gui.views_status_sized"
#define GUI_VIEWS_CURSOR_SUITE "gui.views_cursor"
#define GUI_VIEWS_TOOLBAR_SUITE "gui.views_toolbar"
#define GUI_VIEWS_ACROSS_SUITE "gui.views_across"
#define GUI_VIEWS_WHEEL_SUITE "gui.views_wheel"
#define GUI_VIEWS_TABS_SUITE "gui.views_tabs"
#define GUI_DESKTOP_FILES_SUITE "gui.desktop_files"
#define GUI_TRAY_PROTOCOL_SUITE "gui.tray_protocol"
#define GUI_TRAY_ICONS_SUITE "gui.tray_icons"
#define GUI_MIN_RECT_SUITE "gui.min_rect"
#define GUI_SWITCH_KEYS_SUITE "gui.switch_keys"
#define GUI_WINDOWS_KEY_SUITE "gui.windows_key"
#define GUI_WINDOWS_KEY_EXCLUSIVE_SUITE "gui.windows_key_exclusive"
#define GUI_INPUT_IDLE_SUITE "gui.input_idle"
#define GUI_BUTTON_PICTURE_SUITE "gui.button_picture"
#define GUI_TASK_MENU_SUITE "gui.task_menu"
#define GUI_DESKTOP_SUITE "gui.desktop"
#define GUI_ARRANGE_SUITE "gui.arrange"
#define SHELL_UNNAMED_SUITE "shell.unnamed"
#define SHELL_RUN_BOX_SUITE "shell.run_box"
#define SHELL_EXIT_BOX_SUITE "shell.exit_box"
#define GUI_ANIMATED_RECTS_SUITE "gui.animated_rects"
#define GUI_CUT_BRUSH_SUITE "gui.cut_brush"
#define GUI_PALETTE_TOOLS_SUITE "gui.palette_tools"
#define GUI_TASKMAN_SUITE "gui.taskman"
#define GUI_REGEDIT_SUITE "gui.regedit"
#define GUI_MSPAINT_TOOLS_SUITE "gui.mspaint_tools"
#define GUI_MSPAINT_FILES_SUITE "gui.mspaint_files"
#define GUI_MSPAINT_EDIT_SUITE "gui.mspaint_edit"
#define GUI_MSPAINT_FORMATS_SUITE "gui.mspaint_formats"
#define GUI_MSPAINT_VIEW_SUITE "gui.mspaint_view"
#define GUI_MSPAINT_SPRAY_SUITE "gui.mspaint_spray"
#define GUI_MSPAINT_TEXT_SUITE "gui.mspaint_text"
#define GUI_MSPAINT_SHAPES_SUITE "gui.mspaint_shapes"
#define GUI_MSPAINT_SELECT_SUITE "gui.mspaint_select"
#define GUI_MSPAINT_IMAGE_SUITE "gui.mspaint_image"
#define GUI_MSPAINT_BOXES_SUITE "gui.mspaint_boxes"
#define GUI_MSPAINT_WALLPAPER_SUITE "gui.mspaint_wallpaper"
#define GUI_MSPAINT_BIG_SUITE "gui.mspaint_big"
#define GUI_DESTROY_FAMILY_SUITE "gui.destroy_family"
#define GUI_PLACEMENT_SUITE "gui.placement"
#define GUI_DIB_RLE_SUITE "gui.dib_rle"
#define GUI_END_DIALOG_OWNER_SUITE "gui.end_dialog_owner"
#define GUI_MSPAINT_START_SUITE "gui.mspaint_start"
#define GUI_WORDPAD_START_SUITE "gui.wordpad_start"
#define GUI_WORDPAD_FILES_SUITE "gui.wordpad_files"
#define GUI_WORDPAD_INSERT_SUITE "gui.wordpad_insert"
#define GUI_WORDPAD_FORMAT_SUITE "gui.wordpad_format"
#define GUI_WORDPAD_EDIT_SUITE "gui.wordpad_edit"
#define GUI_WORDPAD_DRAG_SUITE "gui.wordpad_drag"
#define GUI_WORDPAD_PASTE_SUITE "gui.wordpad_paste"
#define GUI_WORDPAD_BOXES_SUITE "gui.wordpad_boxes"
#define GUI_WORDPAD_FONTS_SUITE "gui.wordpad_fonts"
#define USER_END_SESSION_SUITE "user.end_session"
#define GUI_SHELL_EXECUTE_SUITE "gui.shell_execute"
#define GUI_FOLDER_KEYS_SUITE "gui.folder_keys"
#define CONSOLE_WINDOW_SUITE "console.window"
#define CONSOLE_FONTS_SUITE "console.fonts"
#define CONSOLE_AUTO_SUITE "console.auto"
#define CONSOLE_GLYPHS_SUITE "console.glyphs"
#define CONSOLE_GLYPHS_SCREENDUMP_SUITE "console.glyphs_screendump"
#define CONSOLE_KEYS_SUITE "console.keys"
#define CONSOLE_KEYS_CTRL_SUITE "console.keys_ctrl"
#define CONSOLE_TYPED_SUITE "console.typed"
#define CONSOLE_TYPED_SCREENDUMP_SUITE "console.typed_screendump"
#define CONSOLE_MENU_SUITE "console.menu"
#define CONSOLE_MENU_SCREENDUMP_SUITE "console.menu_screendump"
#define CONSOLE_MENU_ENDED_SUITE "console.menu_ended"
#define K32_PRIVPROFILE_SUITE "k32.privprofile"
#define K32_RESDATA_SUITE "k32.resdata"
#define K32_MOVEFILEEX_SUITE "k32.movefileex"
#define K32_FORMAT_MESSAGE_SUITE "k32.format_message"
#define K32_LOCALTIME_SUITE "k32.localtime"
#define K32_LOCALE_SUITE "k32.locale"
#define K32_FILES_SUITE "k32.files"
#define COMPONENT_VOLUME_SUITE "component.volume"
#define COMPONENT_RESTART_SUITE "component.restart"
#define COMPONENT_WAVE_SUITE "component.wave"
#define COMPONENT_FM_SUITE "component.fm"
#define COMPONENT_FM_NONE_SUITE "component.fm_none"
#define COMPONENT_FM_RESTART_SUITE "component.fm_restart"
#define COMPONENT_NET_RESTART_SUITE "component.tcpip_restart"
#define WINSOCK_LINK_SUITE "winsock.link"
#define WINSOCK_LINK_TOY_SUITE "winsock.link_toy"
#define WINSOCK_LINK_DIES_SUITE "winsock.link_dies"
#define WINSOCK_LINK_NONE_SUITE "winsock.link_none"
#define WINSOCK_SOCKETS_SUITE "winsock.sockets"
#define WINSOCK_SOCKETS_TOY_SUITE "winsock.sockets_toy"
#define WINSOCK_SOCKETS_DIES_SUITE "winsock.sockets_dies"
#define WINSOCK_SOCKETS_RESTART_SUITE "winsock.sockets_restart"
#define WINSOCK_WAIT_SUITE "winsock.wait"
#define WINSOCK_FILES_SUITE "winsock.files"
#define WINSOCK_WAIT_RESTART_SUITE "winsock.wait_restart"
#define WINSOCK_LOOPBACK_SUITE "winsock.loopback"
#define WINSOCK_THREAD_ENDS_SUITE "winsock.thread_ends"
#define WINSOCK_SERVER_ENDS_SUITE "winsock.server_ends"
#ifdef CONFIG_GUI
#define GUI_SOCKET_MESSAGES_SUITE "gui.socket_messages"
#define GUI_NAME_MESSAGES_SUITE "gui.name_messages"
#endif
#define DSOUND_BUFFERS_SUITE "dsound.buffers"
#define DSOUND_BUFFERS_NONE_SUITE "dsound.buffers_none"
#define DSOUND_MIX_SUITE "dsound.mix"
#define GUI_WINMM_WAVEOUT_SUITE "gui.winmm_waveout"
#define GUI_WINMM_PLAYSOUND_SUITE "gui.winmm_playsound"
#define GUI_WINMM_MIDI_SUITE "gui.winmm_midi"
#define GUI_WINMM_TIME_SUITE "gui.winmm_time"
#define GUI_MMTASK_SUITE "gui.mmtask"
#define DDRAW_OBJECT_SUITE "ddraw.object"
#define DDRAW_DISPLAY_SUITE "ddraw.display"
#define DDRAW_SURFACE_SUITE "ddraw.surface"
#define DDRAW_BLIT_SUITE "ddraw.blit"
#define DDRAW_CHAIN_SUITE "ddraw.chain"
#define DDRAW_STUBS_SUITE "ddraw.stubs"
#define DSOUND_NONE_SUITE "dsound.none"
#define DSOUND_DEVICE_SUITE "dsound.device"
#define DSOUND_PLAY_SUITE "dsound.play"
#define DSOUND_STREAM_SUITE "dsound.stream"
#define DDRAW_VBLANK_SUITE "ddraw.vblank"
#define DDRAW_MODE_SUITE "ddraw.mode"
#define DDRAW_PALETTE_SUITE "ddraw.palette"
#define DDRAW_PRIMARY_SUITE "ddraw.primary"
#define DDRAW_CLIPPER_SUITE "ddraw.clipper"
#define DDRAW_DC_SUITE "ddraw.dc"
#define DDRAW_FLIP_SUITE "ddraw.flip"
#define DDRAW_FLIP_SHOWN_SUITE "ddraw.flip_shown"
#define DDRAW_FLIP_PACED_SUITE "ddraw.flip_paced"
#define DDRAW_GDI_SHOWN_SUITE "ddraw.gdi_shown"
#define DDRAW_LOST_SUITE "ddraw.lost"
#define DDRAW_GDI_SUITE "ddraw.gdi"
#define DDRAW_DEMO_SUITE "ddraw.demo"
#define GUI_PINBALL_CALLS_SUITE "gui.pinball_calls"
#define GUI_DISPLAY_MODES_SUITE "gui.display_modes"
#define GUI_DISPLAY_OWNERS_SUITE "gui.display_owners"
#define GUI_ARRANGE_OWNERS_SUITE "gui.arrange_owners"
#define GUI_OWNED_POPUPS_SUITE "gui.owned_popups"
#define GUI_OWNER_CORNERS_SUITE "gui.owner_corners"
#define GUI_SHOWN_PLACED_SUITE "gui.shown_placed"
#define GUI_PLACED_GONE_SUITE "gui.placed_gone"
#define GUI_BUTTON_LOOKS_SUITE "gui.button_looks"
#define GUI_DISPLAY_SHELL_SUITE "gui.display_shell"
#define GUI_DRAW_SPEED_SUITE "gui.draw_speed"
#define GUI_DRAW_SENT_SUITE "gui.draw_sent"
#define GUI_DRAW_SHOWN_WHOLE_SUITE "gui.draw_shown_whole"
#define GUI_DESK_PATTERN_SUITE "gui.desk_pattern"
#define GUI_COMCTL32_SHEET_SUITE "gui.comctl32_sheet"
#define GUI_DISPLAY_PROPERTIES_SUITE "gui.display_properties"
#define GUI_CONTROL_PANEL_SUITE "gui.control_panel"
#define COMPONENT_VOLUME_DIES_SUITE "component.volume_dies"
#define COMPONENT_VOLUME_FULL_SUITE "component.volume_full"
#define FS_MOUNT_SUITE "fs.mount"
#define K32_MAPPING_FILE_SUITE "k32.mapping_file"
#define K32_FOREIGN_LIBRARY_SUITE "k32.foreign_library"
#define K32_FOREIGN_DRIVE_SUITE "k32.foreign_drive"
#define K32_DOS_CONSOLE_PARENT_SUITE "k32.dos_console_parent"
#define K32_DOS_SCREEN_PARENT_SUITE "k32.dos_screen_parent"
#define K32_CONSOLE_RAW_SUITE "k32.console_raw"
#define K32_DOS_KEYS_SUITE "k32.dos_keys"
#define K32_DOS_CHARS_SUITE "k32.dos_chars"
#define K32_DOS_TEMPLATE_SUITE "k32.dos_template"
#define K32_DOS_RUN_SUITE "k32.dos_run"
#define K32_DOS_RUN_CD_SUITE "k32.dos_run_cd"
#define K32_DOS_KNOWN_SUITE "k32.dos_known"
#define K32_DOS_COMMAND_SUITE "k32.dos_command"
#define K32_DOS_PIF_SUITE "k32.dos_pif"
#define K32_DOS_LISTED_SUITE "k32.dos_listed"
#define K32_DOS_ENDINGS_SUITE "k32.dos_endings"
#define K32_DOS_SESSION_SUITE "k32.dos_session"
#define GUI_DOS_CLOSE_AWARE_SUITE "gui.dos_close_aware"
#define GUI_DOS_CLOSING_SUITE "gui.dos_closing"
#define GUI_DOS_CHILD_TITLE_SUITE "gui.dos_child_title"
#define GUI_DOS_BAT_WINDOW_SUITE "gui.dos_bat_window"
#define GUI_DOS_BAT_SHELL_SUITE "gui.dos_bat_shell"
#define GUI_DOS_REFUSED_CLOSE_SUITE "gui.dos_refused_close"
#define GUI_DOS_TERMINATED_SUITE "gui.dos_terminated"
#define GUI_DOS_PIF_SUITE "gui.dos_pif"
#define GUI_DOS_CLOSED_ACTIVE_SUITE "gui.dos_closed_active"
#define GUI_DOS_EDIT_KNOWN_SUITE "gui.dos_edit_known"
#define K32_DOS_FILES_SUITE "k32.dos_files"
#define K32_DOS_DIRS_SUITE "k32.dos_dirs"
#define K32_FOREIGN_NO_HOST_SUITE "k32.foreign_no_host"
#define K32_FOREIGN_CATALOG_SUITE "k32.foreign_catalog"
#define VM86_LOW_MEMORY_SUITE "vm86.low_memory"
#define VM86_RUN_SUITE "vm86.run"
#define VM86_FLAGS_SUITE "vm86.flags"
#define VM86_STOPPED_SUITE "vm86.stopped"
#define VM86_PROTECTED_SUITE "vm86.protected"
#define VM86_VIDEO_SUITE "vm86.video"
#define GUI_FOREIGN_NE_SUITE "gui.foreign_ne"
#define GUI_W16_RUN_SUITE "gui.w16_run"
#define GUI_W16_RUN_CD_SUITE "gui.w16_run_cd"
#define GUI_W16_WATCH_SUITE "gui.w16_watch"
#define GUI_W16_EXTRACT_ICON_SUITE "gui.w16_extract_icon"
#define GUI_W16_MENU_EDGE_SUITE "gui.w16_menu_edge"
#define GUI_W16_GAME_SUITE "gui.w16_game"
#define GUI_WRITE_README_SUITE "gui.write_readme"
#define GUI_ACROBAT_SETUP_SUITE "gui.acrobat_setup"
#define GUI_W16_ISDEL_SUITE "gui.w16_isdel"
#define K32_DISK_PROGRAMS_SUITE "k32.disk_programs"
#define FS_UNMOUNTED_SUITE "fs.unmounted"
#define FS_CD_SUITE "fs.cd"
#define FS_CD_EMPTY_SUITE "fs.cd_empty"
#define FS_CD_CHANGE_SUITE "fs.cd_change"
#define GUI_CD_DRIVE_SUITE "gui.cd_drive"
#define FS_REMOUNT_SUITE "fs.remount"
#define VWIN32_READ_SUITE "vwin32.read"
#define VWIN32_WRITE_SUITE "vwin32.write"
#define VWIN32_DISK_SUITE "vwin32.disk"
#define FS_PROFILE_SUITE "fs.profile"
#define K32_PROFILE_BLANK_SUITE "k32.profile_blank"
#define FS_PROFILE_KILLED_SUITE "fs.profile_killed"
#define FS_FILES_SUITE "fs.files"
#define FS_OPENS_SUITE "fs.opens"
#define FS_D_SUITE "fs.d"
#define FS_IDE_SUITE "fs.ide"
#define FS_IDE_FALLBACK_SUITE "fs.ide_fallback"
#define FS_DIRS_SUITE "fs.dirs"
#define FS_FIND_SUITE "fs.find"
#define FS_TIMES_SUITE "fs.times"

#define PE_RELOC_SUITE "pe.reloc"

#define PE_DLL_IMPORTS_SUITE "pe.dll_imports"

#define PE_DLL_ATTACH_SUITE "pe.dll_attach"

#define K32_MODULES_SUITE "k32.modules"

#define K32_LOAD_LIBRARY_SUITE "k32.loadlibrary"

#define DLL_VC2_IMPLICIT_SUITE "dll.vc2.implicit"

#define DLL_VC2_DATA_SUITE "dll.vc2.data"

#define DLL_VC2_RELOCATED_SUITE "dll.vc2.relocated"

#define DLL_VC2_EXPLICIT_SUITE "dll.vc2.explicit"

#define DLL_VC2_ATTACH_SUITE "dll.vc2.attach"

#define CRT_VC2_EMPTY_MAIN_SUITE "crt.vc2.empty_main"

#define CRT_VC2_HELLO_SUITE "crt.vc2.hello"

/*
 * Any preserved W95T program: it says itself whether it passed, and what it
 * printed and the status it exited with are the harness's to judge (ADR-049).
 */
#define W95T_RUN_SUITE "w95t.run"
/* The same for a probe that reads page 0, which is mapped on Windows 95. */
#define W95T_RUN_PAGE_ZERO_SUITE "w95t.run_page_zero"
#define GUI_CLASS_PROBE_SUITE "gui.class_probe"
#define GUI_CREATE_SUITE "gui.create"
#define GUI_CLASS_MODULE_SUITE "gui.class_module"
#define GUI_MESSAGES_SUITE "gui.messages"
#define GUI_FRAME_SUITE "gui.frame"
#define GUI_EDGES_SUITE "gui.edges"
#define GUI_QUERIES_SUITE "gui.queries"
#define GUI_SCROLL_API_SUITE "gui.scroll_api"
#define GUI_CLIPBOARD_SUITE "gui.clipboard"
#define GUI_CLIP_FORMATS_SUITE "gui.clipboard_formats"
#define OLE_CLIPBOARD_SUITE "ole.clipboard"
#define GUI_CONTROLS_SUITE "gui.controls"
#define GUI_STRINGS_SUITE "gui.strings"
#define GUI_WINDOWS_SUITE "gui.windows"
#define GUI_DIALOG_KEYS_SUITE "gui.dialog_keys"
#define GUI_RIGHT_CLICK_SUITE "gui.right_click"
#define GUI_SYSTEM_MENU_SUITE "gui.system_menu"
#define GUI_GDI_PRINT_SUITE "gui.gdi_print"
#define GUI_BITMAPS_SUITE "gui.bitmaps"
#define GUI_REGIONS_SUITE "gui.regions"
#define GUI_DC_STATE_SUITE "gui.dc_state"
#define GUI_CLIP_SUITE "gui.clip"
#define GUI_OWED_MEANWHILE_SUITE "gui.owed_meanwhile"
#define GUI_EARLY_ERASE_SUITE "gui.early_erase"
#define GUI_UPDATE_SUITE "gui.update"
#define GUI_FONTS_SUITE "gui.fonts"
#define GUI_TEXT_LONG_SUITE "gui.text_long"
#define GUI_GAMEGDI_SUITE "gui.gamegdi"
#define GUI_ICONS_SUITE "gui.icons"
#define GUI_SHELL_SUITE "gui.shell"
#define GUI_COMDLG_SUITE "gui.comdlg"
#define GUI_MEMO_SUITE "gui.memo"
#define GUI_MEMO_KEYS_SUITE "gui.memo_keys"
#define GUI_MEMO_MOUSE_SUITE "gui.memo_mouse"
#define GUI_EDIT_READONLY_SUITE "gui.edit_readonly"
#define GUI_ABOUT_SUITE "gui.about"
#define GUI_FRAME_SCREENDUMP_SUITE "gui.frame_screendump"
#define GUI_GDI_SUITE "gui.gdi"
#define GUI_GDI_SCREENDUMP_SUITE "gui.gdi_screendump"
#define GUI_DIALOG_SUITE "gui.dialog"
#define GUI_DIALOG_SCREENDUMP_SUITE "gui.dialog_screendump"
#define GUI_SCROLLBAR_SUITE "gui.scrollbar"
#define GUI_SCROLLBAR_SCREENDUMP_SUITE "gui.scrollbar_screendump"
#define GUI_COMBO_SUITE "gui.combo"
#define GUI_COMBO_SCREENDUMP_SUITE "gui.combo_screendump"
#define GUI_OWNER_DRAW_SUITE "gui.owner_draw"
#define GUI_OWNER_DRAW_SCREENDUMP_SUITE "gui.owner_draw_screendump"
#define GUI_TOOL_WINDOW_SUITE "gui.tool_window"
#define GUI_TOOL_WINDOW_SCREENDUMP_SUITE "gui.tool_window_screendump"
#define GUI_ABOUT_BOX_SUITE "gui.about_box"
#define GUI_ABOUT_BOX_SCREENDUMP_SUITE "gui.about_box_screendump"
#define GUI_BROWSE_BOX_SUITE "gui.browse_box"
#define GUI_BROWSE_BOX_SCREENDUMP_SUITE "gui.browse_box_screendump"
#define GUI_UNCOVER_SUITE "gui.uncover"
#define GUI_MVP2_SUITE "gui.mvp2"
#define GUI_FOREIGN_WINDOW_SUITE "gui.foreign_window"
#define GUI_FOREIGN_WINDOW_SCREENDUMP_SUITE "gui.foreign_window_screendump"
#define GUI_FOREIGN_STAY_SUITE "gui.foreign_stay"
#define GUI_FOREIGN_STAY_SCREENDUMP_SUITE "gui.foreign_stay_screendump"
#define GUI_MVP2_SCREENDUMP_SUITE "gui.mvp2_screendump"
#define GUI_MVP2_FAULT_SUITE "gui.mvp2_fault"
#define GUI_MVP2_U02PAINT_SUITE "gui.mvp2_u02paint"
#define GUI_CLICK_SUITE "gui.click"
#define GUI_MOUSE_EVENT_SUITE "gui.mouse_event"
#define GUI_KEYBOARD_SUITE "gui.keyboard"
#define GUI_NOTIFY_SUITE "gui.notify"
#define GUI_DRAWTEXTEX_SUITE "gui.drawtextex"
#define GUI_HOOKS_SUITE "gui.hooks"
#define GUI_HOOKS_CBT_SUITE "gui.hooks_cbt"
#define GUI_USER_TEXT_SUITE "gui.user_text"
#define GUI_USER_QUEUE_SUITE "gui.user_queue"
#define GUI_USER_WINDOWS_SUITE "gui.user_windows"
#define GUI_PALETTE_SUITE "gui.palette"
#define GUI_GDI_PAINT_SUITE "gui.gdi_paint"
#define GUI_GDI_STATE_SUITE "gui.gdi_state"
#define GUI_SECTION_SUITE "gui.section"
#define GUI_SECTION_COST_SUITE "gui.section_cost"
#define GUI_ITEMS_ACROSS_SUITE "gui.items_across"
#define GUI_WALLPAPER_SUITE "gui.wallpaper"
#define GUI_METAFILE_SUITE "gui.metafile"
#define GUI_METAFILE_TEXT_SUITE "gui.metafile_text"
#define GUI_GRAY_SUITE "gui.gray"
#define GUI_HIDE_RULES_SUITE "gui.hide_rules"
#define GUI_ARC_SUITE "gui.arc"
#define GUI_COMBO_OWNER_SUITE "gui.combo_owner"
#define GUI_LISTBOX_TABS_SUITE "gui.listbox_tabs"
#define GUI_LIST_MANY_SUITE "gui.list_many"
#define GUI_MADE_TEXT_SUITE "gui.made_text"
#define GUI_SCROLLBAR_BRUSH_SUITE "gui.scrollbar_brush"
#define GUI_COMBO_SIMPLE_SUITE "gui.combo_simple"
#define GUI_LIST_HEIGHTS_SUITE "gui.list_heights"
#define GUI_MANY_DCS_SUITE "gui.many_dcs"
#define GUI_MAPPED_COPY_SUITE "gui.mapped_copy"
#define GUI_EDIT_SELECT_SUITE "gui.edit_select"
#define GUI_EDIT_SCROLL_SUITE "gui.edit_scroll"
#define GUI_WORDPAD_USER_SUITE "gui.wordpad_user"
#define GUI_WORDPAD_GDI_SUITE "gui.wordpad_gdi"
#define GUI_CLIP_VIEWER_SUITE "gui.clip_viewer"
#define GUI_LOOP_FILTERS_SUITE "gui.loop_filters"
#define GUI_BOX_INIT_SUITE "gui.box_init"
#define GUI_DIALOG_FOCUS_SUITE "gui.dialog_focus"
#define GUI_CHILD_ORDER_SUITE "gui.child_order"
#define GUI_CAPTION_ICON_SUITE "gui.caption_icon"
#define GUI_SYSTEM_COLORS_SUITE "gui.system_colors"
#define GUI_DRAW_CAPTION_SUITE "gui.draw_caption"
#define GUI_SIMPLE_STATIC_SUITE "gui.simple_static"
#define GUI_CONTROL_MESSAGES_SUITE "gui.control_messages"
#define GUI_MENU_TIMERS_SUITE "gui.menu_timers"
#define GUI_MENU_WAITS_SUITE "gui.menu_waits"
#define GUI_MENU_BUTTONS_SUITE "gui.menu_buttons"
#define GUI_ICON_MENU_SUITE "gui.icon_menu"
#define GUI_MDI_SUITE "gui.mdi"
#define GUI_MDI_RULES_SUITE "gui.mdi_rules"
#define GUI_MDI_FRAME_SUITE "gui.mdi_frame"
#define GUI_MDI_FRAME_SCREENDUMP_SUITE "gui.mdi_frame_screendump"
#define GUI_PEEK_INPUT_SUITE "gui.peek_input"
#define GUI_WHEEL_SUITE "gui.wheel"
#define GUI_WHEEL_LINES_SUITE "gui.wheel_lines"
#define GUI_WHEEL_CONTROLS_SUITE "gui.wheel_controls"
#define GUI_RESIZE_CHILDREN_SUITE "gui.resize_children"
#define GUI_MONO_BRUSH_SUITE "gui.mono_brush"
#define GUI_PAGES_SUITE "gui.pages"
#define USER_MENUEX_SUITE "user.menuex"
#define USER_MENU_LEVELS_SUITE "user.menu_levels"
#define USER_MENU_CASCADE_SUITE "user.menu_cascade"
#define USER_MENU_CROSSING_SUITE "user.menu_crossing"
#define USER_MENU_PAINT_SUITE "user.menu_paint"
#define USER_MENU_SENDS_SUITE "user.menu_sends"
#define GUI_CLIP_PAINT_SUITE "gui.clip_paint"
#define GUI_CLIP_CARRY_SUITE "gui.clip_carry"
#define USER_CHAR_CLASS_SUITE "user.char_class"
#define USER_ENUM_PROPS_SUITE "user.enum_props"
#define USER_RUNTIME_CALLS_SUITE "user.runtime_calls"
#define GUI_RUNTIME_DRAW_SUITE "gui.runtime_draw"
#define GUI_BOX_ANSWERS_SUITE "gui.box_answers"
#define GUI_BOX_LAYOUT_SUITE "gui.box_layout"
#define GUI_BOX_INDIRECT_SUITE "gui.box_indirect"
#define GUI_HELD_DC_SUITE "gui.held_dc"
#define GUI_OWN_DC_SUITE "gui.own_dc"
#define GUI_GIVEN_DC_SUITE "gui.given_dc"
#define GUI_EMPTY_BAR_SUITE "gui.empty_bar"
#define GUI_FRAME_STYLES_SUITE "gui.frame_styles"
#define GUI_MANY_CLASSES_SUITE "gui.many_classes"
#define GUI_FATAL_BOX_SUITE "gui.fatal_box"
#define GUI_BOX_FACE_SUITE "gui.box_face"
#define GUI_EDIT_HOLLOW_SUITE "gui.edit_hollow"
#define GUI_BAR_SHOWN_SUITE "gui.bar_shown"
#define GUI_RAISE_ACROSS_SUITE "gui.raise_across"
#define GUI_GROUP_RAISE_SUITE "gui.group_raise"
#define GUI_BUSY_ACTIVATION_SUITE "gui.busy_activation"
#define GUI_LATE_FOCUS_SUITE "gui.late_focus"
#define GUI_CLICK_SCREENDUMP_SUITE "gui.click_screendump"
#define GUI_CLICK_ACTIVATE_SUITE "gui.click_activate"
#define GUI_CLICK_ACTIVATE_SCREENDUMP_SUITE "gui.click_activate_screendump"
#define GUI_CLICK_ACTIVATE_SCENE "click_activate"
#define GUI_CLICK_SCENE "click"
#define GUI_TYPE_SUITE "gui.type"
#define GUI_TYPE_SCREENDUMP_SUITE "gui.type_screendump"
#define GUI_TYPE_SCENE "type"
#define GUI_CALC_SUITE "gui.calc"
#define GUI_CALC_SCREENDUMP_SUITE "gui.calc_screendump"
#define GUI_CALC_SCENE "calc"
/* The Calculator's display, the STATIC it writes each number into. */
#define CALC_DISPLAY_ID 0x019EU
/*
 * The Scientific view has a display of its own, which the Calculator writes
 * instead once View > Scientific is chosen; the standard one keeps " 0.".
 */
#define GUI_CALC_SCIENTIFIC_SUITE "gui.calc_scientific"
#define GUI_CALC_SCIENTIFIC_SCENE "calc_scientific"
#define CALC_SCIENTIFIC_DISPLAY_ID 0x019DU
#define GUI_NOTEPAD_SUITE "gui.notepad"
#define GUI_NOTEPAD_SCREENDUMP_SUITE "gui.notepad_screendump"
#define GUI_NOTEPAD_SCENE "notepad"
#define GUI_NOTEPAD_TYPE_SUITE "gui.notepad_type"
#define GUI_NOTEPAD_TYPE_SCREENDUMP_SUITE "gui.notepad_type_screendump"
#define GUI_NOTEPAD_TYPE_SCENE "notepad_type"
#define GUI_NOTEPAD_WRAP_SUITE "gui.notepad_wrap"
#define GUI_NOTEPAD_WRAP_SCREENDUMP_SUITE "gui.notepad_wrap_screendump"
#define GUI_NOTEPAD_WRAP_SCENE "notepad_wrap"
#define GUI_MEMO_SCROLL_SUITE "gui.memo_scroll"
#define GUI_MEMO_SCROLL_SCREENDUMP_SUITE "gui.memo_scroll_screendump"
#define GUI_MEMO_SCROLL_SCENE "memo_scroll"
#define GUI_GRIP_SUITE "gui.grip"
#define GUI_GRIP_SCREENDUMP_SUITE "gui.grip_screendump"
#define GUI_GRIP_SCENE "grip"
#define GUI_EDIT_CONTEXT_SUITE "gui.edit_context"
#define GUI_EDIT_CONTEXT_SCREENDUMP_SUITE "gui.edit_context_screendump"
#define GUI_EDIT_CONTEXT_SCENE "edit_context"
#define GUI_KEYBOARD_MENU_SUITE "gui.keyboard_menu"
#define GUI_KEYBOARD_MENU_SCREENDUMP_SUITE "gui.keyboard_menu_screendump"
#define GUI_KEYBOARD_MENU_SCENE "keyboard_menu"
#define EDIT_CONTEXT_EDIT_ID 15U
#define MEMO_SCROLL_EDIT_ID 15U
#define GUI_NOTEPAD_SCROLL_SUITE "gui.notepad_scroll"
#define GUI_NOTEPAD_CALC_SUITE "gui.notepad_calc"
#define GUI_NOTEPAD_FILE_SUITE "gui.notepad_file"
#define GUI_NOTEPAD_FINAL_SUITE "gui.notepad_final"
#define GUI_NOTEPAD_FINAL_SCREENDUMP_SUITE "gui.notepad_final_screendump"
#define GUI_NOTEPAD_FINAL_SCENE "notepad_final"
#define GUI_NOTEPAD_FIND_SUITE "gui.notepad_find_box"
#define GUI_NOTEPAD_FIND_SCREENDUMP_SUITE "gui.notepad_find_box_screendump"
#define GUI_NOTEPAD_FIND_SCENE "notepad_find"
#define GUI_NOTEPAD_SCROLL_SCREENDUMP_SUITE "gui.notepad_scroll_screendump"
#define GUI_NOTEPAD_SCROLL_SCENE "notepad_scroll"
/* Notepad's text box, the one child of its window. */
#define NOTEPAD_EDIT_ID 0x000FU
#ifdef CONFIG_GUI
/* Asked whether to save what was typed: Tab to No, then Space (HID usages). */
static const uint16_t notepad_dont_save[] = {0x2B, 0x2C};
#define NOTEPAD_DONT_SAVE_LEN (sizeof(notepad_dont_save) / sizeof(notepad_dont_save[0]))
/* Escape, to close the context menu the script left open, so the window can close. */
static const uint16_t edit_context_escape[] = {0x29};
/* Esc closes the system menu, and Esc again ends the loop it left selected. */
static const uint16_t keyboard_menu_escape[] = {0x29, 0x29};
#define KEYBOARD_MENU_ESCAPE_LEN (sizeof(keyboard_menu_escape) / sizeof(keyboard_menu_escape[0]))
#define EDIT_CONTEXT_ESCAPE_LEN (sizeof(edit_context_escape) / sizeof(edit_context_escape[0]))
/* Setup asks whether to quit when its wizard is closed: Enter is its default, Yes. */
static const uint16_t setup_quit_yes[] = {0x28};
#define SETUP_QUIT_YES_LEN (sizeof(setup_quit_yes) / sizeof(setup_quit_yes[0]))
#endif
#define GUI_WINDOW_SUITE "gui.window"
#define GUI_WINDOW_SCREENDUMP_SUITE "gui.window_screendump"
#define GUI_WINDOW_SCENE "window"
#define GUI_SETUP_SCREENDUMP_SUITE "gui.setup_screendump"
#define GUI_SETUP_SCENE "setup"
#define GUI_CLOSE_SUITE "gui.close"
#define GUI_CLICK_TITLE_SIZE 128U

/*
 * The same program, three times in one boot: each run gets a new address
 * space, loads from the same boot objects, and gives everything back.
 */
#define PROCESS_REPEAT_SUITE "process.repeat"

#define PROCESS_REPEAT_CYCLES 3

#define FAULT_THEN_RUN_SUITE "process.fault_then_run"

/* The module a two-program boot names its second program by. */
#define NEXT_PROGRAM_NAME "NEXT.EXE"

/*
 * TG15: A, B, then A again, each spawned from its boot object, run to its end
 * and reaped before the next, with a PID of its own (spec section 18.5).
 */
#define PROCESS_SEQUENCE_SUITE "process.sequence"
#define PROCESS_SEQUENCE_RUNS 3

/*
 * TG15: two processes alive at once, with a page each at the same address,
 * alternated by the controller (spec sections 9.6 and 18.6).
 */
#define PROCESS_ISOLATION_SUITE "process.isolation"

/* TG15: the pool's limit, reached with processes that are ready and never run. */
#define PROCESS_POOL_FULL_SUITE "process.pool_full"
#define PROCESS_SPAWN_SUITE "process.spawn"
#define PROCESS_SPAWN_CONTROL_SUITE "process.spawn_control"

/*
 * TG16: two threads of one process taking turns on explicit yields, the
 * primary thread and a worker the controller starts at the program's
 * SCHED_WORKER_EXPORT (ADR-060).
 */
#define SCHED_THREADS_SUITE "sched.threads"
#define SCHED_WORKER_EXPORT "SchedWorker"

/*
 * TG16: two processes of two threads each, all four queued, so that the
 * scheduler itself switches between processes as well as within one.
 */
#define SCHED_PROCESSES_SUITE "sched.processes"

/*
 * The fewest switches there can be: the four threads in turn for every round
 * and for the primaries' one extra yield, then each primary once more to exit
 * after its worker has returned. A preemption only adds to them.
 */
#define SCHED_PROCESSES_SWITCHES (4 * (APP_SCHED_ROUNDS + 1) + 2)

/*
 * TG16: a process ending while one of its threads waits for the CPU, by
 * ExitProcess from the primary thread or by a fault in the worker, and a
 * fault in one process while another's threads wait.
 */
#define SCHED_EXIT_WITH_WORKER_SUITE "sched.exit_with_worker"
#define SCHED_THREAD_FAULT_SUITE "sched.thread_fault"
#define SCHED_FAULT_OTHER_RUNS_SUITE "sched.fault_other_runs"

/*
 * TG17: the scheduler program's two threads, each with x87 state of its own
 * that every switch has to keep (i386-cpu-contract section 6.3, ADR-061).
 */
#define SCHED_X87_SUITE "sched.x87"
#define SCHED_X87_RUNS 2U

/*
 * TG17: the same x87 program built to spin instead of yield, so every switch
 * that has to keep its state is a preemption.
 */
#define SCHED_X87_PREEMPT_SUITE "sched.x87_preempt"

/*
 * TG17: threads that never call the kernel, one process's two or two
 * processes' four, moved on only by the timer (spec section 18.7).
 */
#define SCHED_PREEMPT_SUITE "sched.preempt"
#define SCHED_PREEMPT_PROCESSES_SUITE "sched.preempt_processes"
#define SCHED_PARK_STORM_SUITE "sched.park_storm"

/*
 * TG17: a thread blocked until another of its process returns, and a process
 * ended with one of its threads blocked (spec section 11.6).
 */
#define SCHED_WAIT_SUITE "sched.wait"
#define SCHED_EXIT_WHILE_BLOCKED_SUITE "sched.exit_while_blocked"

/* TG17: the PIT ticking under a program, and never while the kernel runs. */
#define TIMER_TICK_SUITE "timer.tick"
#define TIMER_KERNEL_WORK_SUITE "timer.kernel_work"
#define IRQ_STRESS_SUITE "irq.stress"

/*
 * TG18: a program that makes its own threads through CreateThread, and the
 * same program built so that its primary thread ends first and the process
 * with its last thread (spec section 12.1, ADR-062).
 */
#define THREAD_API_SUITE "thread.api"
#define THREAD_EXIT_LAST_SUITE "thread.exit_last"

/*
 * TG18: a timed wait the timer has to end, with every thread of the boot
 * blocked meanwhile, so the kernel idles until it does.
 */
#define THREAD_TIMEOUT_SUITE "thread.timeout"
#define THREAD_TIMEOUT_BUSY_SUITE "thread.timeout_busy"
#define SCHED_KERNEL_SWITCH_SUITE "sched.kernel_switch"
#define SCHED_KERNEL_LOCK_SUITE "sched.kernel_lock"
#define SCHED_KERNEL_LOCK_EXIT_SUITE "sched.kernel_lock_exit"
#define SCHED_KERNEL_TIME_SUITE "sched.kernel_time"
#define SCHED_KERNEL_PREEMPT_SUITE "sched.kernel_preempt"
#define THREAD_INTERLOCKED_SUITE "thread.interlocked"
#define SCHED_TORTURE_SUITE "sched.torture"

/* TG18: two threads with values of their own in the same TLS slots (spec section 12.2). */
#define THREAD_TLS_SUITE "thread.tls"
#define K32_LOAD_DATA_SUITE "k32.load_library_ex"

/*
 * TG18: two threads taking turns in one critical section (spec section
 * 12.3), and the multithreaded C runtime that needs them.
 */
#define THREAD_CRITSEC_SUITE "thread.critsec"

/*
 * A section that four threads want at once, with every quantum cut to a
 * hundredth of a tick (ADR-1000).
 */
#define THREAD_CRITSEC_FOUGHT_SUITE "thread.critsec_fought"

/*
 * TG18: a CreateThread worker that writes to the kernel's image, while
 * another process's threads run.
 */
#define THREAD_FAULT_ISOLATED_SUITE "thread.fault_isolated"

/*
 * TG20: what the kernel copied in from a program outlives the program
 * rewriting and freeing it from a callback and from another thread.
 */
#define USER_COPY_LIFETIME_SUITE "user.copy_lifetime"

/* TG20: a closed handle's value never names the object that reuses its slot. */
#define HANDLE_STALE_SUITE "handle.stale"

/*
 * TG18, and the end of the protected-runtime specification (section 26):
 * every part of it in one boot, one program or pair after another, each held
 * to its own suite's checks, and every frame back at the end.
 */
#define FINISH_LINE_SUITE "finish.line"
#define FINISH_D02_PROGRAM "D02LOAD.EXE"
#define FINISH_MEMORY_PROGRAM "M03VPROT.EXE"
#define FINISH_FAULT_PROGRAM "app_ring3_null_read.exe"
#define FINISH_ISOLATION_FIRST "app_isolation_a.exe"
#define FINISH_ISOLATION_SECOND "app_isolation_b.exe"
#define FINISH_SPIN_PROGRAM "app_spin_a.exe"
#define FINISH_X87_PROGRAM "app_x87.exe"
#define FINISH_THREADS_PROGRAM "app_threads.exe"
#define FINISH_TLS_PROGRAM "app_tls.exe"
#define FINISH_T01_PROGRAM "T01THRD.EXE"
#define FINISH_LAST_PROGRAM "M01VALL.EXE"

/* TG18: two processes at once, each with a CreateThread worker, moved on by the timer. */
#define THREAD_PROCESSES_SUITE "thread.processes"

/*
 * The fewest switches from one process to the other that show them taking
 * turns: into the first, over to the second, and back to the first.
 */
#define THREAD_PROCESSES_SPACE_LOADS 3U

/* What Win32 calls the page fault a read of page 0 raises. */
#define SCHED_ACCESS_VIOLATION 0xC0000005U

/* A name no test gives a module, for the spawn that has to be refused. */
#define MISSING_PROGRAM_NAME "NOSUCH.EXE"

/* More than the M17 program has, and a table with more is a failed check. */
#define RELOC_SITES_CAPACITY 128

/*
 * What tests/fixtures/app.c imports, recorded in the fixture's own report.
 * The count comes from the fixture's contract, not from the loader.
 */
#define FIXTURE_IMPORT_SYMBOLS 3

/* Over a kilobyte of section table and data directories. */
static PeHeaders pe_headers;

/*
 * The suites read, and call KERNEL32 for, the process they have just built or
 * that has just stopped, as one of its threads would. The kernel itself never
 * does: it names the process it works on (ADR-064).
 */
static void inspect(Win32Process *process)
{
    execution_context_impersonate(process);
}

/*
 * A Win32 address, read where the program sees it. That works whenever the
 * program's directory is the one loaded, which it is from the moment the space
 * is created until the suite ends (ADR-054).
 */
static const uint8_t *win32_bytes(uint32_t address)
{
    return (const uint8_t *) (uintptr_t) address;
}

/*
 * Raising an exception on purpose is the only way to show that the IDT
 * actually dispatches, and a breakpoint is the one trap whose handler can
 * return, so the rest of the boot proceeds normally afterwards.
 */
static void run_idt_dispatch_check(void)
{
    extern const uint8_t idt_dispatch_resume[];
    TrapFrame frame;

    idt_expect_exception(IDT_VECTOR_BREAKPOINT);
    __asm__ __volatile__("int3\n"
                         ".globl idt_dispatch_resume\n"
                         "idt_dispatch_resume:\n");

    /*
     * The resume address is where the CPU says the trap happened, so a frame
     * whose fields were shifted by one slot would put some other word there.
     * The segment slots are the part the common entry path builds by hand;
     * the kernel keeps GS null (ADR-352).
     */
    bool captured = idt_expected_frame(&frame);

    qemu_test_check("idt_dispatch", captured);
    qemu_test_check("trap_frame_segments",
                    captured && frame.vector == IDT_VECTOR_BREAKPOINT && frame.error_code == 0 &&
                        frame.eip == (uint32_t) (uintptr_t) idt_dispatch_resume &&
                        TRAP_FRAME_SELECTOR(frame.cs) == GDT_SELECTOR_KERNEL_CODE &&
                        TRAP_FRAME_SELECTOR(frame.ds) == GDT_SELECTOR_KERNEL_DATA &&
                        TRAP_FRAME_SELECTOR(frame.es) == GDT_SELECTOR_KERNEL_DATA &&
                        TRAP_FRAME_SELECTOR(frame.gs) == GDT_SELECTOR_NULL);
}

/*
 * The fault path has to be exercised by something the kernel is not expecting,
 * so this raises an invalid opcode and never returns.
 */
static void run_fault_report_check(void)
{
    __asm__ __volatile__("ud2");
}

/*
 * No device sits on line 5 of a QEMU pc, so a software interrupt to its
 * vector reaches the registry exactly as that line would (ADR-079).
 */
#define IRQ_TEST_LINE 5U

typedef struct
{
    uint32_t calls;
    uint32_t line;
    uint32_t vector;
    uint32_t cpl;
} IrqProbe;

static void irq_probe_handler(uint32_t line, void *context, const TrapFrame *frame)
{
    IrqProbe *probe = context;

    probe->calls++;
    probe->line = line;
    probe->vector = frame->vector;
    probe->cpl = TRAP_FRAME_SELECTOR(frame->cs) & 3U;
}

static void run_irq_dispatch_checks(void)
{
    IrqProbe probe = {0};
    uint16_t open_before = pic_open_lines();

    qemu_test_check("irq_register",
                    irq_register(IRQ_TEST_LINE, irq_probe_handler, &probe) == IrqOk);
    qemu_test_check("irq_register_taken",
                    irq_register(IRQ_TEST_LINE, irq_probe_handler, &probe) == IrqTaken);
    qemu_test_check("irq_register_bad_line",
                    irq_register(IRQ_LINES, irq_probe_handler, &probe) == IrqBadLine &&
                        irq_register(IRQ_TEST_LINE + 1, NULL, NULL) == IrqBadLine);
    qemu_test_check("irq_register_keeps_mask", pic_open_lines() == open_before);
    qemu_test_check("irq_timer_registered", irq_register(0, irq_probe_handler, &probe) == IrqTaken);

    __asm__ __volatile__("int $0x25" : : : "memory");

    qemu_test_check("irq_handler_called", probe.calls == 1 && irq_served(IRQ_TEST_LINE) == 1);
    qemu_test_check("irq_handler_arguments", probe.line == IRQ_TEST_LINE &&
                                                 probe.vector == PIC_VECTOR_BASE + IRQ_TEST_LINE &&
                                                 probe.cpl == 0);

    /* A slave line is useless without the master's cascade line open. */
    irq_unmask(12);
    uint16_t open_slave = pic_open_lines();
    if ((open_before & (1U << 12)) == 0) {
        irq_mask(12);
    }
    if ((open_before & (1U << 2)) == 0) {
        irq_mask(2);
    }
    qemu_test_check("irq_unmask_cascade", (open_slave & 0x1004U) == 0x1004U);
    qemu_test_check("irq_mask", pic_open_lines() == open_before);
}

/* A thread nothing ever runs, for the scheduler's queue to hold and give back. */
static Thread irq_save_thread;

/*
 * A step that must not be interrupted turns interrupts off and puts them back
 * as it found them, on or off, however deep it nests; so do the scheduler's
 * own steps, which threads will call from kernel code with interrupts on
 * (ADR-353). The open cases run inside an interruptible section, the one way
 * the controller has of running with them on.
 */
static void run_irq_save_checks(void)
{
    uint32_t outer = cpu_interrupts_save();
    bool closed_inside = cpu_interrupts_enabled();

    cpu_interrupts_restore(outer);
    bool closed_after = cpu_interrupts_enabled();

    irq_window_enter();
    outer = cpu_interrupts_save();
    uint32_t inner = cpu_interrupts_save();
    bool open_inner = cpu_interrupts_enabled();

    cpu_interrupts_restore(inner);
    bool open_between = cpu_interrupts_enabled();

    cpu_interrupts_restore(outer);
    bool open_after = cpu_interrupts_enabled();
    irq_window_leave();

    qemu_test_check("irq_flag_kept", !closed_inside && !closed_after && !open_inner &&
                                         !open_between && open_after && !cpu_interrupts_enabled());

    /* Queued twice is a panic, so the second add proves the remove took it out. */
    scheduler_add(&irq_save_thread);
    bool added_closed = !cpu_interrupts_enabled();

    irq_window_enter();
    scheduler_remove(&irq_save_thread);
    bool removed_open = cpu_interrupts_enabled();

    scheduler_add(&irq_save_thread);
    bool added_open = cpu_interrupts_enabled();

    scheduler_remove(&irq_save_thread);
    irq_window_leave();

    qemu_test_check("sched_core_closed",
                    added_closed && removed_open && added_open && !cpu_interrupts_enabled());
}

/*
 * A line nobody registered must be closed and reported, never ignored. It is
 * opened first, since every line starts masked and a mask left alone would
 * prove nothing.
 */
static void run_irq_unregistered_check(void)
{
    irq_unmask(IRQ_TEST_LINE);
    __asm__ __volatile__("int $0x25" : : : "memory");
}

/*
 * A kernel page fault has to be diagnosable from the log (TG10). Written in
 * assembly because a null dereference in C is undefined, and the compiler is
 * free to turn it into a trap that never touches memory.
 */
static void run_page_fault_null_check(void)
{
    __asm__ __volatile__("movl 0x0, %%eax" : : : "eax", "memory");
}

/*
 * A write in the reserved kernel arena, where nothing is ever mapped
 * (ADR-051). Above the kernel stack window, which starts right after the
 * direct map.
 */
static void run_page_fault_reserved_check(void)
{
    __asm__ __volatile__("movl $0, 0xF0000000" : : : "memory");
}

static void write_debug_range(const char *name, PhysRange range)
{
    serial_write("DEBUG: ");
    serial_write(name);
    serial_putc('=');
    serial_write_hex8(range.base);
    serial_putc('-');
    serial_write_hex8((uint32_t) (range.base + range.size));
    serial_putc('\n');
}

/*
 * A kernel stack that overflows has to fault on its guard page rather than
 * run into the slot below. Both ends of the stack are written first, so the
 * fault is the guard's and not a stack that was never mapped.
 */
static void run_kernel_stack_guard_check(void)
{
    VmSpace *kernel = paging_kernel_space();
    KernelStack stack;
    uint32_t pa;
    uint32_t flags;

    if (kernel_stack_map(kernel, 0, &stack) != KernelStackOk) {
        qemu_test_check("kernel_stack_mapped", false);
        return;
    }

    write_debug_range("kernel_stack", (PhysRange) {stack.base, stack.top - stack.base});

    qemu_test_check("kernel_stack_mapped",
                    stack.top - stack.base == KERNEL_STACK_SIZE &&
                        vm_lookup(kernel, stack.base, &pa, &flags) &&
                        flags == (VmPagePresent | VmPageWritable) &&
                        !vm_lookup(kernel, stack.base - KERNEL_STACK_GUARD_SIZE, NULL, NULL));

    volatile uint32_t *bottom = (volatile uint32_t *) (uintptr_t) stack.base;
    volatile uint32_t *top = (volatile uint32_t *) (uintptr_t) (stack.top - sizeof(uint32_t));
    *bottom = 0xC0FFEE01U;
    *top = 0xC0FFEE02U;
    qemu_test_check("kernel_stack_writable", *bottom == 0xC0FFEE01U && *top == 0xC0FFEE02U);

    __asm__ __volatile__("movl $0, -4(%0)" : : "r"(stack.base) : "memory");
}

/*
 * What the physical allocator has free, taken three ways. Equal bytes alone
 * would pass a leak that happened to be matched by an unrelated release, and
 * equal frames alone would miss a few stray bytes; the range count catches
 * memory given back in a place that no longer merges with its neighbours.
 */
typedef struct
{
    uint64_t bytes;
    size_t frames;
    size_t ranges;
} PhysSnapshot;

static PhysSnapshot phys_snapshot(const PhysAllocator *allocator)
{
    PhysSnapshot snapshot;
    snapshot.bytes = phys_available_bytes(allocator);
    snapshot.frames = phys_free_frames(allocator);
    snapshot.ranges = phys_available_count(allocator);

    return snapshot;
}

static bool phys_snapshot_equal(PhysSnapshot a, PhysSnapshot b)
{
    return a.bytes == b.bytes && a.frames == b.frames && a.ranges == b.ranges;
}

/*
 * The memory once the programs are gone. What they left on the clipboard
 * outlives them and is the machine's, so it goes first: an emptying that
 * kept a frame still shows.
 */
static PhysSnapshot phys_snapshot_after(const PhysAllocator *allocator)
{
#ifdef CONFIG_GUI
    user32_clipboard_release();
#endif

    return phys_snapshot(allocator);
}

/*
 * What context_probe stores: EBX, ESI, EDI and EBP after the switch back, then
 * ESP before and after it.
 */
#define CONTEXT_PROBE_WORDS 6

void context_probe(KernelContext *from, const KernelContext *to, uint32_t out[CONTEXT_PROBE_WORDS]);

/* The two sides of the round trip; a switch has nowhere else to keep them. */
static KernelContext probe_context;
static KernelContext probe_target;
static uint32_t probe_target_esp;
static bool probe_target_ran;

/*
 * Runs on the kernel stack it was started on, and leaves by switching back.
 * The callee-saved registers are overwritten first, so values that survive
 * the round trip were restored by the switch rather than left alone.
 */
__attribute__((noreturn)) static void context_probe_target(void)
{
    probe_target_esp = cpu_stack_pointer();
    probe_target_ran = true;

    __asm__ __volatile__("xorl %%ebx, %%ebx\n"
                         "xorl %%esi, %%esi\n"
                         "xorl %%edi, %%edi\n"
                         :
                         :
                         : "ebx", "esi", "edi");

    context_switch(&probe_target, &probe_context);
    panic("a finished probe context was resumed");
}

static void run_context_switch_checks(const SuiteContext *context)
{
    VmSpace *kernel = paging_kernel_space();
    KernelStack stack;
    uint32_t out[CONTEXT_PROBE_WORDS];
    PhysSnapshot before = phys_snapshot(context->allocator);

    if (kernel_stack_map(kernel, 0, &stack) != KernelStackOk) {
        qemu_test_check("context_switch_roundtrip", false);
        return;
    }

    /* A return slot the target never returns through, as a call would leave. */
    probe_target.esp = stack.top - sizeof(uint32_t);
    probe_target.eip = (uint32_t) (uintptr_t) context_probe_target;

    context_probe(&probe_context, &probe_target, out);

    serial_write("DEBUG: context_target_esp=");
    serial_write_hex8(probe_target_esp);
    serial_putc('\n');

    qemu_test_check("context_switch_entered", probe_target_ran && probe_target_esp >= stack.base &&
                                                  probe_target_esp < stack.top);
    qemu_test_check("context_switch_roundtrip", out[0] == 0x11111111U && out[1] == 0x22222222U &&
                                                    out[2] == 0x33333333U &&
                                                    out[3] == 0x44444444U && out[4] == out[5]);

    kernel_stack_unmap(kernel, 0);
    qemu_test_check("kernel_stack_returned",
                    phys_snapshot_equal(phys_snapshot(context->allocator), before));
}

/* How deep any thread gone so far reached into its kernel stack (ADR-076's margin). */
static void report_kernel_stacks(void)
{
    serial_write("KSTACK_DEEPEST: bytes=");
    serial_write_dec(thread_kernel_stack_deepest());
    serial_putc('\n');
}

static void report_phys(const char *label, PhysSnapshot snapshot)
{
    serial_write("PHYS_FREE: ");
    serial_write(label);
    serial_write(" bytes=");
    serial_write_dec((uint32_t) snapshot.bytes);
    serial_write(" frames=");
    serial_write_dec((uint32_t) snapshot.frames);
    serial_write(" ranges=");
    serial_write_dec((uint32_t) snapshot.ranges);
    serial_putc('\n');
}

static PhysRange allocator_metadata_range(const PhysAllocator *allocator)
{
    PhysRange range;
    range.base = (uint32_t) (uintptr_t) allocator;
    range.size = (uint32_t) sizeof(*allocator);

    return range;
}

static bool ranges_overlap(PhysRange a, PhysRange b)
{
    return a.base < b.base + b.size && b.base < a.base + a.size;
}

static bool is_range_inside(PhysRange inner, PhysRange outer)
{
    return inner.base >= outer.base &&
           (uint64_t) inner.base + inner.size <= (uint64_t) outer.base + outer.size;
}

/*
 * The kernel image covers the stack and the allocator's own state, so proving
 * it is reserved proves all three. Both ends are checked as well as the whole,
 * because a reservation that was clipped would still contain its own middle.
 */
static bool is_kernel_reserved(const PhysAllocator *allocator, PhysRange kernel)
{
    PhysRange first = {kernel.base, 1};
    PhysRange last = {kernel.base + kernel.size - 1, 1};

    return phys_is_range_usable(allocator, kernel) && !phys_is_range_available(allocator, kernel) &&
           !phys_is_range_available(allocator, first) &&
           !phys_is_range_available(allocator, last) &&
           !phys_is_range_available(allocator, boot_memory_stack_range());
}

/*
 * Being unavailable is not enough on its own, since memory the allocator does
 * not manage is also unavailable. Releasing the module and taking it back
 * exclusively is what shows it was genuinely held.
 */
static bool is_range_held(PhysAllocator *allocator, PhysRange range)
{
    if (phys_is_range_available(allocator, range)) {
        return false;
    }

    if (!phys_is_range_usable(allocator, range)) {
        return true;
    }

    if (phys_release_range(allocator, range) != PhysOk) {
        return false;
    }

    if (!phys_is_range_available(allocator, range)) {
        return false;
    }

    return phys_reserve_range(allocator, range, PhysReserveExclusive) == PhysOk &&
           !phys_is_range_available(allocator, range);
}

/*
 * The allocator's state lives in .bss and so is already covered by the kernel
 * reservation. What has to be shown is that it cannot be handed out, and that
 * an allocation lands on memory nothing else owns and gives it all back.
 */
static bool is_allocator_region_sound(const SuiteContext *context, PhysRange kernel)
{
    const BootInfo *info = context->boot_info;
    PhysAllocator *allocator = context->allocator;
    PhysRange metadata = allocator_metadata_range(allocator);

    if (!is_range_inside(metadata, kernel)) {
        return false;
    }

    if (phys_is_range_available(allocator, metadata)) {
        return false;
    }

    size_t count_before = phys_available_count(allocator);
    uint64_t bytes_before = phys_available_bytes(allocator);

    PhysRange probe;
    if (phys_allocate_aligned_range(allocator, 0x1000, 0x1000, &probe) != PhysOk) {
        return false;
    }

    write_debug_range("phys_probe", probe);

    bool sound = (probe.base & 0xFFF) == 0 && phys_is_range_usable(allocator, probe) &&
                 !phys_is_range_available(allocator, probe) && !ranges_overlap(probe, kernel) &&
                 !ranges_overlap(probe, metadata);

    for (size_t i = 0; i < info->bootloader_ranges_len; i++) {
        sound = sound && !ranges_overlap(probe, info->bootloader_ranges[i]);
    }

    for (size_t i = 0; i < info->modules_len; i++) {
        PhysRange module;
        module.base = info->modules[i].start;
        module.size = boot_module_size(&info->modules[i]);

        sound = sound && (module.size == 0 || !ranges_overlap(probe, module));
    }

    sound = sound && phys_release_range(allocator, probe) == PhysOk;

    /* Releasing must merge the range back, not leave the set fragmented. */
    sound = sound && phys_available_count(allocator) == count_before &&
            phys_available_bytes(allocator) == bytes_before;

    return sound;
}

static void run_phys_checks(const SuiteContext *context)
{
    PhysAllocator *allocator = context->allocator;
    PhysRange kernel = boot_memory_kernel_range();

    serial_write("DEBUG: phys_usable_ranges=");
    serial_write_dec((uint32_t) phys_available_count(allocator));
    serial_putc('\n');
    serial_write("DEBUG: phys_available_bytes=");
    serial_write_dec((uint32_t) phys_available_bytes(allocator));
    serial_putc('\n');
    write_debug_range("phys_kernel", kernel);

    qemu_test_check("kernel_reserved", is_kernel_reserved(allocator, kernel));

    const BootModule *application = boot_info_find_application(context->boot_info);
    const BootObject *object = boot_objects_application(context->catalog);
    PhysRange module = {0, 0};

    if (application != NULL) {
        module.base = application->start;
        module.size = boot_module_size(application);
        write_debug_range("phys_module", module);
    }

    if (object != NULL) {
        write_debug_range("phys_object", object->bytes);
    }

    /* The program's bytes are held where the catalog put them, and only there. */
    qemu_test_check("object_reserved", object != NULL && is_range_held(allocator, object->bytes));
    qemu_test_check("module_released",
                    application != NULL && phys_is_range_available(allocator, module));
    qemu_test_check("allocator_region", is_allocator_region_sound(context, kernel));
}

/*
 * A boot with 512 MiB hands the allocator DLL_PREFERRED_BASE as free memory,
 * and highest-fit placement then lands above it. Nothing is placed there by
 * address any more (ADR-054); this is the allocator's own high end.
 */
static void run_phys_high_checks(const SuiteContext *context)
{
    run_phys_checks(context);

    PhysRange dll_base = {DLL_PREFERRED_BASE, ALLOCATION_GRANULARITY};
    qemu_test_check("dll_base_available", phys_is_range_available(context->allocator, dll_base));

    PhysRange probe;
    bool allocated = phys_allocate_aligned_range(context->allocator, ALLOCATION_GRANULARITY,
                                                 ALLOCATION_GRANULARITY, &probe) == PhysOk;

    if (allocated) {
        write_debug_range("phys_high_probe", probe);
    }

    qemu_test_check("highest_fit_above_dll_base",
                    allocated && probe.base > DLL_PREFERRED_BASE &&
                        phys_release_range(context->allocator, probe) == PhysOk);
}

/*
 * Booted with more RAM than the kernel supports: usable memory has to end
 * exactly at the cap, neither short of it nor past it (ADR-052).
 */
static void run_ram_cap_checks(const SuiteContext *context)
{
    const PhysAllocator *allocator = context->allocator;
    uint64_t highest = 0;

    for (size_t i = 0; i < allocator->usable_len; i++) {
        uint64_t end = range_end(allocator->usable[i]);

        if (end > highest) {
            highest = end;
        }
    }

    qemu_test_check("ram_capped", highest == PHYS_MAXIMUM_ADDRESS);
}

void cpu_vme_on_for_test(void);
uint32_t cpu_vme_cr4_for_test(void);

#define CR4_VME_PVI 0x00000003U

/*
 * ADR-400: the boot turned VME off, or found nothing to turn off. On a CPU
 * that reports VME the suite sets it and PVI, as a DOS memory manager may
 * leave them, and holds cpu_vme_off to clearing both, then to finding them
 * off.
 */
static void run_cpu_vme_checks(void)
{
    qemu_test_check("vme_checked_at_boot", kernel_vme_at_boot() != CpuVmeUnchecked);

    if (!cpu_vme_reported()) {
        serial_write_line("CPU_VME: absent");
        qemu_test_check("vme_absent",
                        kernel_vme_at_boot() == CpuVmeAbsent && cpu_vme_off() == CpuVmeAbsent);
        return;
    }

    serial_write_line("CPU_VME: reported");
    qemu_test_check("vme_off_at_boot", (cpu_vme_cr4_for_test() & CR4_VME_PVI) == 0U);

    cpu_vme_on_for_test();
    bool left_on = (cpu_vme_cr4_for_test() & CR4_VME_PVI) == CR4_VME_PVI;
    cpu_vme_t found = cpu_vme_off();

    qemu_test_check("vme_turned_off", left_on && found == CpuVmeTurnedOff &&
                                          (cpu_vme_cr4_for_test() & CR4_VME_PVI) == 0U);
    qemu_test_check("vme_stays_off", cpu_vme_off() == CpuVmeWasOff);
}

/*
 * Where the paging suite maps its test pages: in the private arena, and above
 * the 512 MiB of RAM, so no range a program was given can ever be there.
 */
#define PAGING_TEST_VA 0x70000000U
#define PAGING_TEST_PAGES 64U
#define PATTERN_A 0x5AA5F00DU
#define PATTERN_B 0xC3C3BEEFU

static uint32_t read_through(uint32_t va)
{
    return *(volatile const uint32_t *) (uintptr_t) va;
}

static bool is_supervisor(const VmSpace *space, uint32_t va)
{
    uint32_t flags;

    return vm_lookup(space, va, NULL, &flags) && (flags & VmPageUser) == 0;
}

/* The hardware takes the stricter of the two entries, so a directory entry is enough. */
static bool is_system_arena_supervisor(const VmSpace *space)
{
    for (uint64_t va = PHYSMAP_BASE; va <= 0xFFFFFFFFU; va += 0x400000U) {
        if ((vm_directory_flags(space, (uint32_t) va) & VmPageUser) != 0) {
            return false;
        }
    }

    return true;
}

/*
 * A translation the TLB still holds survives a change to its entry until CR3
 * is reloaded. The page is read once so its translation is cached, then moved
 * to another frame through the same calls the loader uses: only the flush on
 * unmap makes the new frame the one that is read.
 */
static bool is_tlb_invalidated(VmSpace *space, uint32_t second)
{
    uint32_t before = read_through(PAGING_TEST_VA);

    if (vm_unmap_page(space, PAGING_TEST_VA, NULL) != VmOk ||
        vm_map_page(space, PAGING_TEST_VA, second, VmPageWritable) != VmOk) {
        return false;
    }

    return before == PATTERN_A && read_through(PAGING_TEST_VA) == PATTERN_B;
}

static bool are_frames_returned(VmSpace *space, PhysAllocator *allocator)
{
    PhysSnapshot before = phys_snapshot(allocator);

    /* Straddling a table boundary, so two tables come and go. */
    uint32_t va = PAGING_TEST_VA + 0x400000U - (PAGING_TEST_PAGES / 2) * VM_PAGE_SIZE;
    bool mapped =
        vm_map_range(space, va, 0, PAGING_TEST_PAGES * VM_PAGE_SIZE, VmPageWritable) == VmOk;
    bool taken = frame_free_count(allocator) == before.frames - 2;

    vm_unmap_range(space, va, PAGING_TEST_PAGES * VM_PAGE_SIZE);

    return mapped && taken && phys_snapshot_equal(phys_snapshot(allocator), before);
}

/* Where two address spaces each map a page of their own (spec §18.6). */
#define ISOLATION_TEST_VA 0x01000000U
#define SENTINEL_FIRST 0x11111111U
#define SENTINEL_SECOND 0x22222222U

/*
 * Two directories that share the kernel and nothing else: the kernel keeps
 * running whichever is loaded, and each sees only the page it mapped at the
 * one address both use (ADR-054).
 */
static bool are_spaces_isolated(VmSpace *first, VmSpace *second, PhysAllocator *allocator)
{
    uint32_t frames[2];
    const uint32_t flags = VmPageWritable | VmPageUser;

    if (frame_alloc(allocator, &frames[0]) != PhysOk ||
        frame_alloc(allocator, &frames[1]) != PhysOk ||
        vm_map_page(first, ISOLATION_TEST_VA, frames[0], flags) != VmOk ||
        vm_map_page(second, ISOLATION_TEST_VA, frames[1], flags) != VmOk) {
        return false;
    }

    volatile uint32_t *word = (volatile uint32_t *) (uintptr_t) ISOLATION_TEST_VA;
    bool isolated = true;

    paging_activate(first);
    *word = SENTINEL_FIRST;
    paging_activate(second);
    *word = SENTINEL_SECOND;

    for (int round = 0; round < 2; round++) {
        paging_activate(first);
        isolated = isolated && *word == SENTINEL_FIRST;
        paging_activate(second);
        isolated = isolated && *word == SENTINEL_SECOND;
    }

    paging_activate(paging_kernel_space());

    for (int i = 0; i < 2; i++) {
        uint32_t frame;

        vm_unmap_page(i == 0 ? first : second, ISOLATION_TEST_VA, &frame);
        frame_free(allocator, frame);
    }

    return isolated && !vm_lookup(paging_kernel_space(), ISOLATION_TEST_VA, NULL, NULL);
}

/* The kernel image and the direct map are the kernel's own tables, and supervisor. */
static bool are_kernel_entries_shared(const VmSpace *space)
{
    const VmSpace *kernel = paging_kernel_space();
    PhysRange image = boot_memory_kernel_range();
    uint32_t shared;
    uint32_t own;

    return vm_lookup(space, image.base, &shared, NULL) &&
           vm_lookup(kernel, image.base, &own, NULL) && shared == own &&
           vm_lookup(space, PHYSMAP_BASE, &shared, NULL) && shared == 0 &&
           (vm_directory_flags(space, image.base) & VmPageUser) == 0 &&
           (vm_directory_flags(space, PHYSMAP_BASE) & VmPageUser) == 0;
}

/*
 * KERNEL32's thunk pages are the kernel's, mapped once and seen at the same
 * frames, user read-only, by every process directory (ADR-057).
 */
static bool is_k32_image_shared(const VmSpace *space)
{
    const VmSpace *kernel = paging_kernel_space();
    uint32_t shared;
    uint32_t own;
    uint32_t flags;

    return vm_lookup(space, k32_image_thunk_address(0), &shared, &flags) &&
           vm_lookup(kernel, k32_image_thunk_address(0), &own, NULL) && shared == own &&
           flags == (VmPagePresent | VmPageUser) &&
           (vm_directory_flags(space, K32_IMAGE_BASE) & VmPageUser) != 0;
}

/*
 * TG11: two address spaces made and destroyed the way a program's is, with
 * nothing of either left behind.
 */
static void run_space_checks(PhysAllocator *allocator)
{
    PhysSnapshot before = phys_snapshot(allocator);
    VmSpace first;
    VmSpace second;

    if (!qemu_test_check("spaces_created",
                         vm_space_create(&first, allocator, paging_kernel_space()) == VmOk &&
                             vm_space_create(&second, allocator, paging_kernel_space()) == VmOk)) {
        return;
    }

    qemu_test_check("kernel_entries_shared",
                    are_kernel_entries_shared(&first) && are_kernel_entries_shared(&second));
    qemu_test_check("k32_image_shared",
                    is_k32_image_shared(&first) && is_k32_image_shared(&second));
    qemu_test_check("space_isolation", are_spaces_isolated(&first, &second, allocator));
    qemu_test_check("user_below_arena_refused", vm_map_page(&first, VM_USER_BASE - VM_PAGE_SIZE, 0,
                                                            VmPageUser) == VmOutsideUserArena);

    size_t left = vm_space_destroy(&first) + vm_space_destroy(&second);

    qemu_test_check("private_frames_returned",
                    left == 0 && phys_snapshot_equal(phys_snapshot(allocator), before));
}

/* The functions Windows 95 names; FreeLibrary16 it exports by ordinal only. */
static uint32_t k32_named_count(void)
{
    uint32_t named = 0;

    for (uint32_t id = 0; id < k32_registry_count(); id++) {
        named += k32_registry_named(id) ? 1U : 0U;
    }

    return named;
}

/*
 * The image is read where programs see it, as a DLL file would be: the same
 * validator and export parser the loader uses for any other DLL must accept it.
 */
static bool is_k32_image_valid(PeHeaders *headers, PeExports *exports)
{
    const uint8_t *image = (const uint8_t *) (uintptr_t) K32_IMAGE_BASE;
    uint32_t pe_offset;
    uint32_t size_of_image;

    /* The size the validator is given is the one the image claims for itself. */
    memcpy(&pe_offset, image + PE_DOS_LFANEW_OFFSET, sizeof(pe_offset));
    if (pe_offset >= K32_IMAGE_ALIGNMENT) {
        return false;
    }

    uint32_t size_offset =
        pe_offset + PE_SIGNATURE_SIZE + PE_FILE_HEADER_SIZE + PE_OPT_SIZE_OF_IMAGE_OFFSET;
    if (size_offset + sizeof(size_of_image) > K32_IMAGE_ALIGNMENT) {
        return false;
    }
    memcpy(&size_of_image, image + size_offset, sizeof(size_of_image));

    return size_of_image <= K32_IMAGE_MAX_SIZE &&
           pe_validate(image, size_of_image, PeImageLibrary, headers) == PeOk &&
           headers->image_base == K32_IMAGE_BASE &&
           pe_exports_read(headers->data_directory[IMAGE_DIRECTORY_ENTRY_EXPORT], image,
                           headers->size_of_image, exports) == PeOk &&
           exports->names_len == k32_named_count();
}

/*
 * Each thunk read back as bytes: mov eax, its own ID; int 0x30; ret with the
 * registry's argument bytes, and found by its name in the export table, or by
 * its ordinal when Windows 95 gives it no name. An export that is KERNEL32's
 * own code is found where that code is.
 */
static bool are_k32_thunks_sound(const PeHeaders *headers, const PeExports *exports)
{
    const uint8_t *image = (const uint8_t *) (uintptr_t) K32_IMAGE_BASE;

    for (uint32_t id = 0; id < k32_registry_count(); id++) {
        uint32_t rva;
        pe_export_lookup_t found =
            k32_registry_named(id)
                ? pe_exports_find_name(exports, image, k32_registry_name(id), &rva)
                : pe_exports_find_ordinal(exports, image, k32_registry_ordinal(id), &rva);

        if (found != PeExportFound || rva >= headers->size_of_image) {
            return false;
        }

        uint32_t entry = k32_registry_user_entry(id);

        if (entry != SYSDLL_IMAGE_THUNKED) {
            if (K32_IMAGE_BASE + rva != k32_image_user_code_address(entry)) {
                return false;
            }
            continue;
        }

        const uint8_t *thunk = image + rva;
        uint32_t encoded_id;
        uint16_t encoded_bytes;
        uint32_t arg_bytes = k32_registry_arg_bytes(id);

        memcpy(&encoded_id, &thunk[1], sizeof(encoded_id));
        memcpy(&encoded_bytes, &thunk[8], sizeof(encoded_bytes));

        bool ret =
            arg_bytes == 0 ? thunk[7] == 0xC3 : thunk[7] == 0xC2 && encoded_bytes == arg_bytes;

        if (thunk[0] != 0xB8 || encoded_id != id || thunk[5] != 0xCD || thunk[6] != 0x30 || !ret) {
            return false;
        }
    }

    return true;
}

/*
 * The system DLLs' images are all that lives in the system-DLL arena, but for
 * the page that says who runs: every page of each is mapped, and nothing else
 * around or between them.
 */
static bool is_rest_of_system_dll_arena_empty(const VmSpace *space)
{
    for (uint32_t va = VM_SYSTEM_DLL_BASE; va < PHYSMAP_BASE; va += VM_PAGE_SIZE) {
        bool is_taken = va == USER_RUNNING;

        for (uint32_t index = 0; index < system_dll_count(); index++) {
            uint32_t base = system_dll(index)->base;

            is_taken = is_taken || (va >= base && va - base < system_dll_size(index));
        }

        if (vm_lookup(space, va, NULL, NULL) != is_taken) {
            return false;
        }
    }

    return true;
}

static void run_k32_image_checks(const VmSpace *space)
{
    PeHeaders headers;
    PeExports exports;

    if (!qemu_test_check("k32_image_valid", is_k32_image_valid(&headers, &exports))) {
        return;
    }

    qemu_test_check("k32_thunks_decode", are_k32_thunks_sound(&headers, &exports));
    qemu_test_check("system_dll_arena", system_dll_size(0) == headers.size_of_image &&
                                            is_rest_of_system_dll_arena_empty(space));
}

/*
 * TG10's acceptance, as far as it can be shown without ring 3: paging is on,
 * the direct map reaches RAM, a page maps the frame it names, a changed
 * mapping is seen once CR3 is reloaded, nothing of RAM is reachable at its
 * own address, and everything above 0xC0000000 is supervisor only.
 */
static void run_paging_checks(const SuiteContext *context)
{
    VmSpace *space = paging_kernel_space();
    PhysAllocator *allocator = context->allocator;
    uint32_t first = 0;
    uint32_t second = 0;

    qemu_test_check("paging_enabled",
                    (cpu_read_cr0() & CPU_CR0_PAGING) != 0 && cpu_read_cr3() == space->directory);

    bool allocated =
        frame_alloc(allocator, &first) == PhysOk && frame_alloc(allocator, &second) == PhysOk;
    if (!qemu_test_check("frames_allocated", allocated)) {
        return;
    }

    volatile uint32_t *first_word = phys_to_virt(first);
    volatile uint32_t *second_word = phys_to_virt(second);
    *first_word = PATTERN_A;
    *second_word = PATTERN_B;

    qemu_test_check("physmap_rw", (uintptr_t) first_word == PHYSMAP_BASE + first &&
                                      *first_word == PATTERN_A && *second_word == PATTERN_B);

    uint32_t pa = 0;
    bool mapped = vm_map_page(space, PAGING_TEST_VA, first, VmPageWritable) == VmOk;
    qemu_test_check("page_maps_frame", mapped && vm_lookup(space, PAGING_TEST_VA, &pa, NULL) &&
                                           pa == first &&
                                           read_through(PAGING_TEST_VA) == PATTERN_A);

    qemu_test_check("tlb_reload", mapped && is_tlb_invalidated(space, second));
    vm_unmap_page(space, PAGING_TEST_VA, NULL);

    const BootObject *object = boot_objects_application(context->catalog);
    qemu_test_check("no_ram_identity",
                    !vm_lookup(space, first, NULL, NULL) && !vm_lookup(space, second, NULL, NULL) &&
                        (object == NULL || !vm_lookup(space, object->bytes.base, NULL, NULL)));
    qemu_test_check("null_unmapped", !vm_lookup(space, 0, NULL, NULL));

    PhysRange kernel = boot_memory_kernel_range();
    qemu_test_check("kernel_supervisor", is_supervisor(space, kernel.base) &&
                                             is_supervisor(space, range_end(kernel) - 1));
    qemu_test_check("physmap_supervisor", is_supervisor(space, PHYSMAP_BASE + first) &&
                                              is_supervisor(space, PHYSMAP_BASE + kernel.base));
    qemu_test_check("system_arena_supervisor", is_system_arena_supervisor(space));

    frame_free(allocator, first);
    frame_free(allocator, second);

    qemu_test_check("frames_returned", are_frames_returned(space, allocator));

    run_k32_image_checks(space);
    run_space_checks(allocator);
}

/*
 * Every module the bootloader passed has to be kept, the last one included:
 * before ADR-042 anything past the eighth was dropped without a word. Kept
 * means catalogued, and the bootloader's copies are given back (ADR-048).
 */
static void run_many_modules_checks(const SuiteContext *context)
{
    const BootInfo *info = context->boot_info;
    const BootObjectCatalog *catalog = context->catalog;
    bool released = info->modules_len == BOOT_INFO_MODULES_CAPACITY;

    for (size_t i = 0; i < info->modules_len; i++) {
        PhysRange module = {info->modules[i].start, boot_module_size(&info->modules[i])};

        released = released && phys_is_range_available(context->allocator, module);
    }

    qemu_test_check("objects_reserved", catalog->objects_len == BOOT_INFO_MODULES_CAPACITY &&
                                            is_range_held(context->allocator, catalog->storage));
    qemu_test_check("modules_released", released);
    qemu_test_check("last_module_named", boot_info_find_module(info, "LIB127.DLL") ==
                                             &info->modules[BOOT_INFO_MODULES_CAPACITY - 1]);
}

/*
 * ADR-048: each module has a copy of its own inside the catalog's one
 * reservation, clear of everything the bootloader and the kernel own, and can
 * be found by the names its module could.
 */
static void run_boot_objects_checks(const SuiteContext *context)
{
    const BootInfo *info = context->boot_info;
    const BootObjectCatalog *catalog = context->catalog;
    PhysRange storage = catalog->storage;
    bool catalogued = catalog->objects_len == info->modules_len && info->modules_len > 0;
    bool disjoint = !ranges_overlap(storage, boot_memory_kernel_range());
    bool released = true;

    write_debug_range("boot_objects", storage);

    for (size_t i = 0; catalogued && i < catalog->objects_len; i++) {
        const BootModule *module = &info->modules[i];
        const BootObject *object = &catalog->objects[i];
        PhysRange module_range = {module->start, boot_module_size(module)};

        catalogued =
            object->bytes.size == module_range.size && strcmp(object->name, module->name) == 0 &&
            memcmp(boot_object_data(object), phys_to_virt(module->start), module_range.size) == 0;
        disjoint = disjoint && is_range_inside(object->bytes, storage) &&
                   !ranges_overlap(storage, module_range);
        released = released && phys_is_range_available(context->allocator, module_range);
    }

    for (size_t i = 0; i < info->bootloader_ranges_len; i++) {
        disjoint = disjoint && !ranges_overlap(storage, info->bootloader_ranges[i]);
    }

    qemu_test_check("objects_catalogued", catalogued);
    qemu_test_check("objects_reserved",
                    storage.size != 0 && is_range_held(context->allocator, storage));
    qemu_test_check("objects_disjoint", disjoint);
    qemu_test_check("modules_released", released);

    const BootObject *input = boot_objects_find(catalog, BOOT_INPUT_MODULE_NAME);
    const BootObject *application = boot_objects_application(catalog);

    qemu_test_check("object_lookup",
                    input != NULL && (input->flags & BOOT_OBJECT_INPUT) != 0 &&
                        boot_objects_find(catalog, "stdin.txt") == input && application != NULL &&
                        (application->flags & BOOT_OBJECT_INPUT) == 0 &&
                        boot_objects_find(catalog, BOOT_APPLICATION_MODULE_NAME) == application &&
                        boot_objects_find(catalog, "lib002.dll") != NULL &&
                        boot_objects_find(catalog, "MISSING.DLL") == NULL);
    qemu_test_check("boot_objects_intact", boot_objects_intact(catalog));
#ifdef CONFIG_GUI
    /*
     * A GUI boot's COMDLG32.DLL comes from its own module, kept apart from the
     * objects in the same reservation, and the module is given back (ADR-252).
     */
    PhysRange builtin = {info->builtin.start, boot_module_size(&info->builtin)};
    char builtin_name[BOOT_MODULE_NAME_SIZE];

    qemu_test_check(
        "builtin_catalogued",
        info->has_builtin && catalog->has_builtin && builtin.size != 0 &&
            catalog->builtin.bytes.size == builtin.size &&
            is_range_inside(catalog->builtin.bytes, storage) &&
            memcmp(boot_object_data(&catalog->builtin), phys_to_virt(builtin.base), builtin.size) ==
                0 &&
            phys_is_range_available(context->allocator, builtin) &&
            boot_object_file_name(&catalog->builtin, builtin_name, sizeof(builtin_name)) &&
            strcmp(builtin_name, "COMDLG32.DLL") == 0 &&
            boot_objects_find(catalog, "COMDLG32.DLL") == NULL);
#endif
}

static void report_pe_error(pe_error_t error)
{
    serial_write("PE_ERROR: ");
    serial_write_line(pe_error_text(error));
}

/*
 * The program is parsed where the catalog keeps it. Nothing is written back and
 * every read is bounds checked.
 */
static void run_pe_parse_checks(const SuiteContext *context)
{
    const BootObject *application = boot_objects_application(context->catalog);

    if (application == NULL) {
        qemu_test_check("pe_headers", false);
        return;
    }

    pe_error_t error = pe_validate(boot_object_data(application), application->bytes.size,
                                   PeImageExecutable, &pe_headers);

    if (error != PeOk) {
        report_pe_error(error);
        qemu_test_check("pe_headers", false);
        return;
    }

    serial_write_line("PE: machine=i386");
    serial_write_line("PE: format=PE32");
    serial_write_line("PE: subsystem=CUI");

    serial_write("DEBUG: pe_sections=");
    serial_write_dec((uint32_t) pe_headers.sections_len);
    serial_putc('\n');
    serial_write("DEBUG: pe_image_base=");
    serial_write_hex8(pe_headers.image_base);
    serial_putc('\n');
    serial_write("DEBUG: pe_entry_rva=");
    serial_write_hex8(pe_headers.address_of_entry_point);
    serial_putc('\n');

    qemu_test_check("pe_headers", true);
}

/*
 * Every mapped section is compared against the file it came from,
 * so the check needs no constant from the fixture and stays true whatever
 * the linker decides to emit.
 */
static bool section_matches_file(const PeSection *section)
{
    uint32_t copy_size = pe_section_copy_size(section);

    if (copy_size == 0) {
        return false;
    }

    const uint8_t *mapped =
        win32_bytes(process_loaded_image()->image.base + section->virtual_address);
    const uint8_t *file =
        phys_to_virt(process_loaded_image()->file.base + section->pointer_to_raw_data);

    return memcmp(mapped, file, copy_size) == 0;
}

/* A linker that leaves .bss no virtual size gives it as the raw one. */
static uint32_t bss_size(const PeSection *section)
{
    return section->virtual_size != 0 ? section->virtual_size : section->size_of_raw_data;
}

static bool bss_is_zero(const PeSection *section)
{
    const uint8_t *mapped =
        win32_bytes(process_loaded_image()->image.base + section->virtual_address);

    for (uint32_t i = 0; i < bss_size(section); i++) {
        if (mapped[i] != 0) {
            return false;
        }
    }

    return true;
}

/*
 * Everything between the end of one section and the start of the next must be
 * zero. This deliberately measures from VirtualSize, which comes straight out
 * of the file, rather than from the copy length the loader computed: a check
 * expressed in terms of the value under test would hold however wrong that
 * value was. A literal SizeOfRawData copy lands precisely here, because file
 * alignment rounds the raw size up past the end of the section.
 */
static bool image_gaps_are_zero(void)
{
    const PeHeaders *headers = &process_loaded_image()->headers;

    for (size_t i = 0; i < headers->sections_len; i++) {
        const PeSection *section = &headers->sections[i];
        uint32_t gap_start = section->virtual_address + section->virtual_size;
        uint32_t gap_end = headers->size_of_image;

        for (size_t j = 0; j < headers->sections_len; j++) {
            uint32_t other = headers->sections[j].virtual_address;

            if (other >= gap_start && other < gap_end) {
                gap_end = other;
            }
        }

        const uint8_t *gap = win32_bytes(process_loaded_image()->image.base + gap_start);

        for (uint32_t offset = 0; offset < gap_end - gap_start; offset++) {
            if (gap[offset] != 0) {
                return false;
            }
        }
    }

    return true;
}

/*
 * Code and headers read-only and data writable, all of it the program's own
 * (ADR-055). Ring 0 writes a read-only page on an 80386 anyway, so the entries
 * are read rather than a write tried.
 */
static bool image_page_flags_are(uint32_t rva, uint32_t expected)
{
    uint32_t flags;

    return vm_lookup(process_space(), process_loaded_image()->image.base + rva, NULL, &flags) &&
           flags == expected;
}

static bool image_is_protected(const PeSection *text, const PeSection *data, const PeSection *bss)
{
    const uint32_t read_only = VmPagePresent | VmPageUser;
    const uint32_t writable = read_only | VmPageWritable;

    return text != NULL && data != NULL && bss != NULL && image_page_flags_are(0, read_only) &&
           image_page_flags_are(text->virtual_address, read_only) &&
           image_page_flags_are(data->virtual_address, writable) &&
           image_page_flags_are(bss->virtual_address, writable) &&
           image_page_flags_are(bss->virtual_address + bss_size(bss) - 1U, writable);
}

static bool entry_point_is_in_image(void)
{
    const PeHeaders *headers = &process_loaded_image()->headers;
    uint32_t rva = headers->address_of_entry_point;

    if (rva < headers->size_of_headers || rva >= headers->size_of_image) {
        return false;
    }

    for (size_t i = 0; i < headers->sections_len; i++) {
        const PeSection *section = &headers->sections[i];

        if ((section->characteristics & IMAGE_SCN_MEM_EXECUTE) == 0) {
            continue;
        }

        if (rva >= section->virtual_address &&
            rva < section->virtual_address + section->virtual_size) {
            return true;
        }
    }

    return false;
}

/*
 * Free memory just before the program's address space was created, which is
 * what giving the space back has to restore, to the byte (ADR-054).
 */
static PhysSnapshot space_baseline;

/*
 * Whether a screenshot's boot started the display driver before the suite
 * (ADR-403). It runs to the end like the kernel: the suite's programs end
 * around it, and only they are counted.
 */
static bool display_first;

void suites_start_display(const SuiteContext *context)
{
#ifdef CONFIG_GUI
    ComponentBootReport report;

    display_first = true;
    qemu_test_check("display_started",
                    suite_start_components(context, &report) == ComponentBootStarted &&
                        display_is_served());
#else
    (void) context;
#endif
}

static void end_others(const Win32Process *keep)
{
    if (display_first) {
        process_end_others_but_components(keep);
    } else {
        process_end_others(keep);
    }
}

static uint32_t programs_count(void)
{
    return process_count() - (display_first ? components_live() : 0U);
}

#ifdef CONFIG_GUI
static uint32_t programs_running_count(void)
{
    return process_running_count() - (display_first ? components_live() : 0U);
}
#endif

/* No program's thread is the current one: the display driver's may be, having presented last. */
static bool no_program_current(void)
{
    const Thread *thread = thread_current();

    return thread == NULL || (display_first && component_of(thread->process) != NULL);
}

/* Everything the current process holds goes back, and the kernel's directory is loaded. */
static size_t reap_program(void)
{
    Win32Process *process = process_current();

    return process != NULL ? process_reap(process) : 0;
}

/*
 * The process and its address space exist before the program is placed, since
 * DLLs join the space while the program's imports are resolved.
 */
static bool prepare_modules(const SuiteContext *context, const BootObject *program)
{
    Win32Process *process;

    if (program == NULL) {
        program = boot_objects_application(context->catalog);
    }

    space_baseline = phys_snapshot(context->allocator);

    if (program == NULL || process_spawn_empty(context->catalog, context->allocator, program,
                                               &process) != ProcessSpawnOk) {
        return false;
    }

    inspect(process);

    return true;
}

static pe_error_t load_image(const BootObject *application)
{
    return process_load_executable(process_current(), application);
}

static void run_pe_map_checks(const SuiteContext *context)
{
    const BootObject *application = boot_objects_application(context->catalog);

    if (application == NULL) {
        qemu_test_check("image_mapped", false);
        return;
    }

    pe_error_t error =
        prepare_modules(context, application) ? load_image(application) : PeOutOfMemory;

    if (error != PeOk) {
        report_pe_error(error);
        qemu_test_check("image_mapped", false);
        return;
    }

    write_debug_range("pe_image", process_loaded_image()->image);
    write_debug_range("pe_source", process_loaded_image()->file);
    serial_write("DEBUG: pe_entry=");
    serial_write_hex8(process_loaded_image()->entry_point);
    serial_putc('\n');

    qemu_test_check("image_mapped", true);

    const PeSection *text = pe_find_section(&process_loaded_image()->headers, ".text");
    const PeSection *data = pe_find_section(&process_loaded_image()->headers, ".data");
    const PeSection *bss = pe_find_section(&process_loaded_image()->headers, ".bss");

    qemu_test_check("section_text", text != NULL && section_matches_file(text));
    qemu_test_check("section_data", data != NULL && section_matches_file(data));
    qemu_test_check("bss_zero", bss != NULL && bss->pointer_to_raw_data == 0 && bss_is_zero(bss));
    qemu_test_check("raw_clipped", image_gaps_are_zero());
    qemu_test_check("entrypoint_in_image", entry_point_is_in_image());
    qemu_test_check("image_protection", image_is_protected(text, data, bss));
}

/*
 * Where a KERNEL32 export's thunk is, read out of the image at 0xBFF70000 the
 * way a program would find it, rather than asked of the resolver: a resolver
 * that sent every name to the same wrong address would still agree with
 * itself.
 */
static bool k32_thunk_of(const char *name, uint32_t *address_out)
{
    const uint8_t *image = (const uint8_t *) (uintptr_t) K32_IMAGE_BASE;
    PeHeaders headers;
    PeExports exports;
    uint32_t rva;

    if (pe_validate(image, K32_IMAGE_MAX_SIZE, PeImageLibrary, &headers) != PeOk ||
        pe_exports_read(headers.data_directory[IMAGE_DIRECTORY_ENTRY_EXPORT], image,
                        headers.size_of_image, &exports) != PeOk ||
        pe_exports_find_name(&exports, image, name, &rva) != PeExportFound) {
        return false;
    }

    *address_out = K32_IMAGE_BASE + rva;

    return true;
}

/* A KERNEL32 import lands on a thunk, or on one of the exports that are KERNEL32's own code. */
static bool is_k32_thunk(uint32_t address)
{
    if (address >= k32_image_thunk_address(0) &&
        address < k32_image_thunk_address(k32_registry_count())) {
        return true;
    }

    for (uint32_t id = 0; id < k32_registry_count(); id++) {
        uint32_t entry = k32_registry_user_entry(id);

        if (entry != SYSDLL_IMAGE_THUNKED && address == k32_image_user_code_address(entry)) {
            return true;
        }
    }

    return false;
}

static bool exit_process_is_patched(void)
{
    const PeSection *idata = pe_find_section(&process_loaded_image()->headers, ".idata");

    if (idata == NULL) {
        return false;
    }

    uint32_t expected;

    if (!k32_thunk_of("ExitProcess", &expected)) {
        return false;
    }

    for (uint32_t offset = 0; offset + sizeof(uint32_t) <= idata->virtual_size;
         offset += sizeof(uint32_t)) {
        uint32_t entry;
        const uint8_t *at =
            win32_bytes(process_loaded_image()->image.base + idata->virtual_address + offset);

        memcpy(&entry, at, sizeof(entry));

        if (entry == expected) {
            return true;
        }
    }

    return false;
}

/*
 * Every patched slot has to hold a KERNEL32 thunk now. An entry still holding
 * its name descriptor would be an RVA, which is far below the thunks, so the
 * two cannot be confused.
 */
static bool iat_holds_thunks(void)
{
    const PeHeaders *headers = &process_loaded_image()->headers;
    IMAGE_DATA_DIRECTORY directory = headers->data_directory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    uint32_t patched = 0;

    if (directory.VirtualAddress == 0) {
        return false;
    }

    for (uint32_t dll = 0; dll < PE_MAX_IMPORT_DLLS; dll++) {
        uint32_t descriptor = process_loaded_image()->image.base + directory.VirtualAddress +
                              dll * PE_IMPORT_DESCRIPTOR_SIZE;
        uint32_t first_thunk;

        memcpy(&first_thunk, win32_bytes(descriptor + PE_IMPORT_FIRST_THUNK_OFFSET),
               sizeof(first_thunk));

        if (first_thunk == 0) {
            break;
        }

        for (uint32_t index = 0;; index++) {
            uint32_t entry;
            const void *at = win32_bytes(process_loaded_image()->image.base + first_thunk +
                                         index * PE_THUNK_SIZE);

            memcpy(&entry, at, sizeof(entry));

            if (entry == 0) {
                break;
            }

            if (!is_k32_thunk(entry)) {
                return false;
            }

            patched++;
        }
    }

    return patched == process_import_summary()->symbol_count;
}

static void run_pe_import_checks(const SuiteContext *context)
{
    const BootObject *application = boot_objects_application(context->catalog);

    if (application == NULL) {
        qemu_test_check("import_resolved", false);
        return;
    }

    pe_error_t error =
        prepare_modules(context, application) ? load_image(application) : PeOutOfMemory;

    if (error != PeOk) {
        process_report_load_error(process_current(), error);
        qemu_test_check("import_resolved", false);
        return;
    }

    serial_write("IMPORT: KERNEL32.DLL!ExitProcess\n");
    serial_write("DEBUG: import_dlls=");
    serial_write_dec(process_import_summary()->dll_count);
    serial_putc('\n');
    serial_write("DEBUG: import_symbols=");
    serial_write_dec(process_import_summary()->symbol_count);
    serial_putc('\n');

    qemu_test_check("import_resolved", exit_process_is_patched());
    qemu_test_check("import_count",
                    process_import_summary()->dll_count == 1 &&
                        process_import_summary()->symbol_count == FIXTURE_IMPORT_SYMBOLS);
    qemu_test_check("iat_patched", iat_holds_thunks());
}

/*
 * Read back through FS rather than through the structure. Reading the
 * structure would prove only that the thread was created with it; going through
 * the selector is what shows the descriptor's base is right and that an
 * application, which has no other way to reach the block, will find it.
 */
static uint32_t read_thread_field(uint32_t offset)
{
    uint32_t value;

    __asm__ __volatile__("movl %%fs:(%1), %0" : "=r"(value) : "r"(offset));

    return value;
}

/*
 * The thread block is a user page of the program's own arena, at the top of it
 * where lowest-fit placement never reaches (ADR-056).
 */
static bool is_block_in_arena(const Thread *thread)
{
    PhysRange page = {thread->tib, VM_PAGE_SIZE};
    const Region *area = regions_lookup(process_memory(), thread->tib);
    uint32_t flags;

    return thread->tib == THREAD_TIB_AREA_BASE && area != NULL &&
           area->range.base == THREAD_TIB_AREA_BASE && area->range.size == THREAD_TIB_AREA_SIZE &&
           regions_is_committed(process_memory(), page) &&
           vm_lookup(process_space(), thread->tib, NULL, &flags) &&
           flags == (VmPagePresent | VmPageWritable | VmPageUser);
}

/* A mapped stack at the start of one of the window's slots, past its guard. */
static bool is_kernel_stack_slot(KernelStack stack)
{
    uint32_t offset = stack.base - VM_KERNEL_STACKS_BASE - KERNEL_STACK_GUARD_SIZE;

    return stack.base >= VM_KERNEL_STACKS_BASE + KERNEL_STACK_GUARD_SIZE &&
           offset % KERNEL_STACK_SLOT_SIZE == 0 &&
           offset / KERNEL_STACK_SLOT_SIZE < KERNEL_STACK_SLOTS &&
           stack.top - stack.base == KERNEL_STACK_SIZE;
}

/*
 * ESP0 as the CPU will read it on the next entry from ring 3: found through
 * the task register and the live descriptor table, not through the variable
 * the kernel wrote.
 */
static uint32_t live_ring0_stack(void)
{
    struct __attribute__((packed))
    {
        uint16_t limit;
        uint32_t base;
    } gdtr;
    uint16_t task_register;

    __asm__ __volatile__("sgdt %0" : "=m"(gdtr));
    __asm__ __volatile__("str %0" : "=r"(task_register));

    const uint8_t *descriptor = (const uint8_t *) (uintptr_t) (gdtr.base + (task_register & ~7U));
    uint32_t base = (uint32_t) descriptor[2] | ((uint32_t) descriptor[3] << 8) |
                    ((uint32_t) descriptor[4] << 16) | ((uint32_t) descriptor[7] << 24);
    uint32_t esp0;

    memcpy(&esp0, (const uint8_t *) (uintptr_t) base + 4, sizeof(esp0));

    return esp0;
}

/*
 * Left alive on purpose: reaping the process has to destroy every thread it
 * has, not only the current one (finish_program).
 */
static uint32_t second_thread_tid;
static KernelStack second_thread_kernel_stack;

/* A new thread's stack is all reserved, and has its first page, the next to be touched and no
 * other. */
static bool is_new_stack(const Thread *thread)
{
    uint32_t top = thread->stack_base + thread->stack_size;
    PhysRange first = {top - THREAD_STACK_FIRST, THREAD_STACK_FIRST};
    PhysRange next = {first.base - VM_PAGE_SIZE, VM_PAGE_SIZE};
    PhysRange below = {next.base - VM_PAGE_SIZE, VM_PAGE_SIZE};
    uint32_t flags;
    const Region *region = regions_lookup(process_memory(), thread->stack_base);

    return thread->stack_size == THREAD_STACK_SIZE &&
           thread->stack_base % REGIONS_GRANULARITY == 0 && region != NULL &&
           region->range.base == thread->stack_base - THREAD_STACK_MARGIN &&
           region->range.size == thread->stack_size + 2U * THREAD_STACK_MARGIN &&
           thread->stack_low == first.base && regions_is_committed(process_memory(), first) &&
           vm_lookup(process_space(), first.base, NULL, &flags) && (flags & VmPagePresent) != 0 &&
           regions_is_committed(process_memory(), next) &&
           vm_lookup(process_space(), next.base, NULL, &flags) && (flags & VmPagePresent) == 0 &&
           !regions_is_committed(process_memory(), below);
}

/*
 * A second thread of the same process owns its own copy of everything the
 * first one does: the next kernel stack slot, the next thread block page, and
 * a user stack of its own in the same arena.
 */
/* As a program sees it: there to read, not to write, with this thread's ID and block in it. */
static bool is_named_running(const Thread *thread)
{
    uint32_t flags;

    return vm_lookup(process_space(), USER_RUNNING, NULL, &flags) &&
           flags == (VmPagePresent | VmPageUser) &&
           *(const volatile uint32_t *) (USER_RUNNING + USER_RUNNING_TID) == thread->tid &&
           *(const volatile uint32_t *) (USER_RUNNING + USER_RUNNING_BLOCK) == thread->tib;
}

static void run_second_thread_checks(const Thread *primary)
{
    Thread *thread;

    if (thread_create(process_current(), process_address_space(), THREAD_STACK_SIZE, &thread) !=
        ThreadOk) {
        qemu_test_check("thread_second", false);
        return;
    }

    PhysRange stack = {thread->stack_base, thread->stack_size};
    PhysRange block = {thread->tib, VM_PAGE_SIZE};
    uint32_t flags;

    serial_write("DEBUG: second_thread_block=");
    serial_write_hex8(thread->tib);
    serial_putc('\n');
    write_debug_range("second_kernel_stack",
                      (PhysRange) {thread->kernel_stack.base,
                                   thread->kernel_stack.top - thread->kernel_stack.base});

    qemu_test_check("thread_second",
                    thread->tid != primary->tid && thread_find(thread->tid) == thread &&
                        thread->state == ThreadNew && thread->process == primary->process);
    qemu_test_check("thread_second_kernel_stack",
                    is_kernel_stack_slot(thread->kernel_stack) &&
                        thread->kernel_stack.base ==
                            primary->kernel_stack.base + KERNEL_STACK_SLOT_SIZE);
    qemu_test_check("thread_second_block",
                    thread->tib == THREAD_TIB_AREA_BASE + VM_PAGE_SIZE &&
                        regions_is_committed(process_memory(), block) &&
                        vm_lookup(process_space(), thread->tib, NULL, &flags) &&
                        flags == (VmPagePresent | VmPageWritable | VmPageUser));
    qemu_test_check("thread_second_stack",
                    is_new_stack(thread) &&
                        (stack.base >= primary->stack_base + primary->stack_size ||
                         stack.base + stack.size <= primary->stack_base));

    /* Its block describes its own stack, and the first thread's is untouched. */
    const Win32ThreadBlock *second = (const Win32ThreadBlock *) (uintptr_t) thread->tib;
    qemu_test_check(
        "thread_second_tib",
        second->exception_list == 0xFFFFFFFFU && second->stack_high == stack.base + stack.size &&
            second->stack_low == thread->stack_low - VM_PAGE_SIZE &&
            second->last_error == ERROR_SUCCESS && read_thread_field(4) != second->stack_high);

    second_thread_tid = thread->tid;
    second_thread_kernel_stack = thread->kernel_stack;
}

/*
 * A stack is what the header asks for, or CreateThread where that is more, in
 * whole granules, and never under the least nor over the most (ADR-801).
 */
static bool stack_sizes_right(void)
{
    static const struct
    {
        uint32_t reserve;
        uint32_t asked;
        uint32_t size;
    } cases[] = {
        {0, 0, THREAD_STACK_SIZE},      {0x10000, 0x20000, THREAD_STACK_SIZE},
        {0x100000, 0x1000, 0x100000},   {0x100001, 0, 0x110000},
        {0x100000, 0x180000, 0x180000}, {0xFFFFFFFF, 0, THREAD_STACK_SIZE_MAX},
    };
    uint32_t *reserve = &process_loaded_image()->headers.size_of_stack_reserve;
    uint32_t kept = *reserve;
    bool right = true;

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        *reserve = cases[i].reserve;
        right = right && process_stack_size(process_current(), cases[i].asked) == cases[i].size;
    }
    *reserve = kept;

    return right;
}

static void run_thread_checks(const SuiteContext *context)
{
    Thread *thread;

    if (!prepare_modules(context, NULL) || thread_create(process_current(), process_address_space(),
                                                         THREAD_STACK_SIZE, &thread) != ThreadOk) {
        qemu_test_check("app_stack", false);
        return;
    }

    PhysRange stack = {thread->stack_base, thread->stack_size};
    write_debug_range("app_stack", stack);
    qemu_test_check("app_stack", is_new_stack(thread));
    qemu_test_check("stack_sizes", stack_sizes_right());

    serial_write("DEBUG: thread_tid=");
    serial_write_dec(thread->tid);
    serial_putc('\n');
    write_debug_range("kernel_stack",
                      (PhysRange) {thread->kernel_stack.base,
                                   thread->kernel_stack.top - thread->kernel_stack.base});

    qemu_test_check(
        "thread_primary",
        thread->tid != 0 && thread_find(thread->tid) == thread && thread->state == ThreadNew &&
            thread->process == process_current() && is_kernel_stack_slot(thread->kernel_stack) &&
            vm_lookup(paging_kernel_space(), thread->kernel_stack.base, NULL, NULL) &&
            vm_lookup(process_space(), thread->kernel_stack.top - VM_PAGE_SIZE, NULL, NULL));

    thread_make_current(thread);

    serial_write("DEBUG: thread_block=");
    serial_write_hex8(thread_block_address());
    serial_putc('\n');

    qemu_test_check("tib_in_arena", is_block_in_arena(thread));
    qemu_test_check("tss_esp0_current", live_ring0_stack() == thread->kernel_stack.top);
    qemu_test_check("running_page_names_it", is_named_running(thread));
    qemu_test_check("seh_chain_head", read_thread_field(0) == 0xFFFFFFFFU);
    qemu_test_check("thread_stack_bounds",
                    read_thread_field(4) == stack.base + stack.size &&
                        read_thread_field(8) == thread->stack_low - VM_PAGE_SIZE);
    qemu_test_check("thread_last_error", read_thread_field(12) == ERROR_SUCCESS);

    /* The kernel's own writes have to land in the block FS reaches. */
    thread_set_last_error(ERROR_INVALID_PARAMETER);
    qemu_test_check("last_error_per_thread", read_thread_field(12) == ERROR_INVALID_PARAMETER &&
                                                 thread_last_error() == ERROR_INVALID_PARAMETER);

    run_second_thread_checks(thread);
}

/*
 * The object is compared with the module's own bytes, which releasing the range
 * leaves in place, rather than with what the object was meant to contain: the
 * length the build wrote is asserted from the log, separately.
 */
static void run_input_module_checks(const SuiteContext *context)
{
    const BootModule *input = boot_info_find_module(context->boot_info, BOOT_INPUT_MODULE_NAME);
    const BootObject *object = boot_objects_find(context->catalog, BOOT_INPUT_MODULE_NAME);

    qemu_test_check("input_module_found", input != NULL);

    if (input == NULL || object == NULL) {
        qemu_test_check("input_catalogued", false);
        qemu_test_check("input_module_released", false);
        return;
    }

    PhysRange module = {input->start, boot_module_size(input)};

    write_debug_range("input_module", module);
    write_debug_range("input_object", object->bytes);

    serial_write("DEBUG: input_length=");
    serial_write_dec(module.size);
    serial_putc('\n');

    qemu_test_check("input_catalogued",
                    (object->flags & BOOT_OBJECT_INPUT) != 0 && object->bytes.size == module.size &&
                        !range_set_intersects(&module, 1, object->bytes) &&
                        is_range_held(context->allocator, object->bytes) &&
                        memcmp(boot_object_data(object), phys_to_virt(module.base), module.size) ==
                            0);
    qemu_test_check("input_module_released", phys_is_range_available(context->allocator, module));
}

static bool prepare_application(const SuiteContext *context, const BootObject **application_out)
{
    const BootObject *application = boot_objects_application(context->catalog);

    if (application == NULL) {
        return false;
    }

    *application_out = application;

    return true;
}

/*
 * The whole process, ready to start: its image, its DLLs, and its primary
 * thread, current, whose stack and thread block bounds are reported.
 */
/* Whether the program is started on a console it shows, as the runtime kernel will. */
static bool spawn_shown;

static pe_error_t load_application(const SuiteContext *context, const BootObject *application,
                                   PhysRange *stack_out)
{
    const BootObject *input = boot_objects_find(context->catalog, BOOT_INPUT_MODULE_NAME);
    Win32Process *process;
    pe_error_t error = PeOk;

    space_baseline = phys_snapshot(context->allocator);

    process_spawn_error_t spawned =
        spawn_shown ? process_spawn_shown(context->catalog, context->allocator, application, input,
                                          true, &process, &error)
                    : process_spawn(context->catalog, context->allocator, application, input,
                                    &process, &error);

    if (spawned == ProcessSpawnOk || spawned == ProcessSpawnLoadFailed) {
        inspect(process);
    }

    if (spawned == ProcessSpawnLoadFailed) {
        return error;
    }

    if (spawned != ProcessSpawnOk) {
        /* There is no process to name a reason, so the spawn names its own. */
        serial_write("SPAWN_ERROR: ");
        serial_write_line(spawned == ProcessSpawnBadName    ? "BAD_NAME"
                          : spawned == ProcessSpawnPoolFull ? "POOL_FULL"
                                                            : "NO_MEMORY");
        return PeOutOfMemory;
    }

    Thread *thread = process_primary_thread(process);

    stack_out->base = thread->stack_base;
    stack_out->size = thread->stack_size;

    return PeOk;
}

/*
 * The whole of getting a program ready to enter. A program that cannot be
 * loaded has its reason named here, once, whichever suite asked.
 */
/* Free memory at the moment the last program was ready to be entered. */
static PhysSnapshot program_ready_memory;

/*
 * Whether a program was entered, and whether its own directory was loaded
 * throughout, as far as the kernel can see either side of the run (ADR-054).
 */
static bool program_entered;
static bool program_space_loaded;

static bool is_process_space_loaded(void)
{
    const VmSpace *space = process_space();

    return space != NULL && space->directory != paging_kernel_space()->directory &&
           cpu_read_cr3() == space->directory;
}

static bool start_program_object(const SuiteContext *context, const BootObject *program,
                                 PhysRange *stack_out)
{
    const BootObject *application;

    if (!prepare_application(context, &application)) {
        return false;
    }

    pe_error_t error =
        load_application(context, program != NULL ? program : application, stack_out);

    if (error != PeOk) {
        if (process_current() != NULL) {
            process_report_load_error(process_current(), error);
        }
        return false;
    }

    program_ready_memory = phys_snapshot(context->allocator);

    return true;
}

static bool start_program(const SuiteContext *context, PhysRange *stack_out)
{
    return start_program_object(context, NULL, stack_out);
}

/*
 * For a program that allocates nothing that outlives it: everything it loaded
 * while running has to have been given back, to the byte, by the time it has
 * exited. The statically loaded DLLs were mapped before the snapshot and stay.
 */
static void check_memory_returned(const SuiteContext *context)
{
    PhysSnapshot after = phys_snapshot(context->allocator);

    report_phys("before_entry", program_ready_memory);
    report_phys("after_exit", after);
    report_kernel_stacks();

    qemu_test_check("memory_returned", phys_snapshot_equal(after, program_ready_memory));
}

/*
 * The thread arrived exactly at the top of its stack, in ring 3, with the
 * flags only its frame holds, and with FS on its block; and it left from its
 * own kernel stack, which is where the gate puts the call that ends it. A
 * call-style entry would have brought the kernel's own selectors and flags
 * along.
 *
 * RF is not compared. A timer tick taken before the program's first
 * instruction pushes it, and QEMU keeps it set to the end of the block of
 * code the startup code's first call is in: it is the CPU's, not the frame's.
 */
static void check_entered_through_frame(const Thread *thread, PhysRange stack)
{
    ProcessEntryState entry = process_entry_state();

    serial_write("DEBUG: entry_esp=");
    serial_write_hex8(entry.esp);
    serial_write(" entry_eflags=");
    serial_write_hex8(entry.eflags);
    serial_write(" entry_cs=");
    serial_write_hex8(entry.cs);
    serial_write(" exit_esp=");
    serial_write_hex8(thread->context.esp);
    serial_putc('\n');

    qemu_test_check("entered_via_trap_frame",
                    thread->state == ThreadTerminated && thread->frame != NULL &&
                        (uint32_t) (uintptr_t) thread->frame ==
                            thread->kernel_stack.top - sizeof(TrapFrame) &&
                        entry.esp == stack.base + stack.size &&
                        (entry.eflags & ~CPU_EFLAGS_RESUME) == THREAD_INITIAL_EFLAGS &&
                        entry.cs == GDT_SELECTOR_USER_CODE && entry.ss == GDT_SELECTOR_USER_DATA &&
                        entry.fs == GDT_SELECTOR_THREAD_DATA &&
                        thread->context.esp >= thread->kernel_stack.base &&
                        thread->context.esp < thread->kernel_stack.top);
}

/*
 * Coming back at all says the saved kernel context was restored well enough to
 * return through. Landing on the same stack pointer is the part a wrong set of
 * saved registers would get wrong quietly, so it is measured against where the
 * stack actually was rather than against the bounds it has to be somewhere
 * within.
 *
 * Returns false for a program that was stopped rather than terminating: it left
 * no exit status to report.
 */
/*
 * One module's import table, walked through the program's own addresses. No
 * slot may hold an address in the kernel's image, and a KERNEL32 slot has to
 * hold a thunk. Counts the KERNEL32 slots it saw.
 */
static bool module_imports_use_thunks(const PeHeaders *headers, uint32_t base,
                                      uint32_t *kernel32_slots)
{
    PhysRange kernel = boot_memory_kernel_range();
    IMAGE_DATA_DIRECTORY directory = headers->data_directory[IMAGE_DIRECTORY_ENTRY_IMPORT];

    if (directory.VirtualAddress == 0) {
        return true;
    }

    for (uint32_t descriptor = base + directory.VirtualAddress;;
         descriptor += PE_IMPORT_DESCRIPTOR_SIZE) {
        uint32_t name_rva;
        uint32_t iat_rva;

        memcpy(&name_rva, win32_bytes(descriptor + PE_IMPORT_NAME_OFFSET), sizeof(name_rva));
        memcpy(&iat_rva, win32_bytes(descriptor + PE_IMPORT_FIRST_THUNK_OFFSET), sizeof(iat_rva));

        if (name_rva == 0) {
            return true;
        }

        bool from_kernel32 = libk_strcasecmp((const char *) win32_bytes(base + name_rva),
                                             PE_SUPPORTED_DLL_NAME) == 0;

        for (uint32_t slot = base + iat_rva;; slot += PE_THUNK_SIZE) {
            uint32_t address;

            memcpy(&address, win32_bytes(slot), sizeof(address));

            if (address == 0) {
                break;
            }

            if ((address >= kernel.base && address - kernel.base < kernel.size) ||
                (from_kernel32 && !is_k32_thunk(address))) {
                return false;
            }

            *kernel32_slots += from_kernel32 ? 1 : 0;
        }
    }
}

/* The program's imports and those of every DLL loaded with it (spec TG13). */
static bool imports_use_thunks(uint32_t *kernel32_slots)
{
    const ModuleRegistry *registry = process_modules();
    bool clean = module_imports_use_thunks(&process_loaded_image()->headers,
                                           process_loaded_image()->image.base, kernel32_slots);

    for (size_t index = 0; clean && modules_in_order(registry, index) != NULL; index++) {
        const Module *module = modules_in_order(registry, index);

        clean = module_imports_use_thunks(&module->headers, module->image.base, kernel32_slots);
    }

    return clean;
}

/* How the last program run ended. */
static process_outcome_t program_outcome;

static bool run_program(PhysRange stack)
{
    uint32_t esp_before = cpu_stack_pointer();
    uint32_t kernel32_slots = 0;

    qemu_test_check("iat_no_kernel_text", imports_use_thunks(&kernel32_slots));

    uint32_t dispatched_before = syscall_dispatch_count();
    SyscallOrigins origins_before = syscall_origins();

    program_entered = true;
    program_space_loaded = is_process_space_loaded();

    Thread *thread = thread_current();
    process_outcome_t outcome = process_start(process_current());

    program_outcome = outcome;

    program_space_loaded = program_space_loaded && is_process_space_loaded();

    qemu_test_check("kernel_stack_restored", cpu_stack_pointer() == esp_before);
    check_entered_through_frame(thread, stack);

    /*
     * Every program calls the gate at least once: its startup code does. No
     * call may come from ring 0, which would be program code, a DLL's
     * included, that the kernel ran itself.
     */
    SyscallOrigins origins = syscall_origins();
    qemu_test_check("syscall_on_kernel_stack",
                    origins.from_user != origins_before.from_user &&
                        origins.off_kernel_stack == origins_before.off_kernel_stack);
    qemu_test_check("ran_at_cpl3", origins.from_kernel == origins_before.from_kernel);

    /*
     * A program that imports from KERNEL32 and exits has called it at least
     * once, and every such call crosses the gate. One that imports nothing
     * has nothing to say here.
     */
    uint32_t dispatched = syscall_dispatch_count() - dispatched_before;

    serial_write("DEBUG: syscalls=");
    serial_write_dec(dispatched);
    serial_putc('\n');
    if (kernel32_slots != 0 && outcome == ProcessExited) {
        qemu_test_check("via_syscall_gate", dispatched != 0);
    }

    if (outcome != ProcessExited) {
        return false;
    }

    process_report_exit(process_current());

    return true;
}

/*
 * Setting up and running the application is the same sequence whichever
 * program is loaded, and the interesting differences are all in what comes
 * back, so they are reported rather than decided here.
 */
static void run_exit_process_checks(const SuiteContext *context)
{
    PhysRange stack;

    if (!start_program(context, &stack)) {
        qemu_test_check("exit_code", false);
        return;
    }

    write_debug_range("app_stack", stack);
    serial_write("DEBUG: app_entry=");
    serial_write_hex8(process_loaded_image()->entry_point);
    serial_putc('\n');

    if (!run_program(stack)) {
        qemu_test_check("exit_code", false);
        return;
    }

    qemu_test_check("exit_code", true);
}

/*
 * Bytes no successful path may put in the log. Every write that has to be
 * refused is given this text, so that "a refusal wrote nothing" is asserted on
 * the log rather than taken on the word of the return value that refused it.
 */
static const char rejected_text[] = "MUST-NOT-APPEAR\n";

/*
 * A value no entry point ever sets. Seeding the field with it before a call
 * means a check cannot pass because the error happened to be there already, and
 * a call that sets no error is visibly distinguishable from one that sets zero.
 */
#define LAST_ERROR_SENTINEL 0x5A5A5A5A

/*
 * The arguments of a kernel-issued call live where a program's would: in the
 * program's own memory. The kernel's stack and data are not the program's to
 * hand in, and are refused like any other pointer it could not use (ADR-057).
 */
typedef struct
{
    DWORD count;
    DWORD overlapped;
    DWORD old_protect;
    uint8_t buffer[4];
    char text[sizeof(rejected_text)];
} KernelIssuedArguments;

/* One read-write page for the arguments, then one of each kind a call must refuse. */
typedef struct
{
    KernelIssuedArguments *arguments;
    void *read_only;
    void *no_access;
} ProgramMemory;

#define PROGRAM_MEMORY_PAGES 3

static bool write_is_refused(const ProgramMemory *memory, uint32_t handle, uint32_t expected_error)
{
    KernelIssuedArguments *arguments = memory->arguments;

    arguments->count = 0xFFFFFFFFU;
    thread_set_last_error(LAST_ERROR_SENTINEL);

    BOOL result =
        k32_WriteFile(handle, arguments->text, sizeof(rejected_text) - 1, &arguments->count, NULL);

    return result == FALSE && thread_last_error() == expected_error;
}

/* Nothing may be written and no count reported, for a pointer the program could not use. */
static bool write_is_noaccess(DWORD handle, const void *buffer, DWORD *count)
{
    thread_set_last_error(LAST_ERROR_SENTINEL);

    BOOL result = k32_WriteFile(handle, buffer, sizeof(rejected_text) - 1, count, NULL);

    return result == FALSE && thread_last_error() == ERROR_NOACCESS;
}

static bool standard_handles_are_opaque(DWORD input, DWORD output, DWORD error)
{
    DWORD handles[] = {input, output, error};

    for (size_t index = 0; index < sizeof(handles) / sizeof(handles[0]); index++) {
        DWORD handle = handles[index];

        if (handle == 0 || handle == 1 || handle == 2 || handle == INVALID_HANDLE_VALUE) {
            return false;
        }
    }

    /* Three streams, three values: a program is entitled to tell them apart. */
    return input != output && output != error && input != error;
}

/*
 * The error paths are exercised from here rather than from the program, because
 * a call the kernel makes itself can be given arguments no compiler would emit.
 * None of these writes anything: a successful kernel-issued write would put
 * APP_STDOUT: lines in the log that no application produced.
 */
static void check_handle_and_write_errors(const ProgramMemory *memory)
{
    KernelIssuedArguments *arguments = memory->arguments;
    DWORD input = k32_GetStdHandle(STD_INPUT_HANDLE);
    DWORD output = k32_GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD error = k32_GetStdHandle(STD_ERROR_HANDLE);

    qemu_test_check("stdout_handle", standard_handles_are_opaque(input, output, error) &&
                                         k32_GetStdHandle(STD_OUTPUT_HANDLE) == output);

    qemu_test_check("stdout_type_char", k32_GetFileType(output) == FILE_TYPE_CHAR &&
                                            k32_GetFileType(error) == FILE_TYPE_CHAR &&
                                            k32_GetFileType(input) == FILE_TYPE_CHAR);

    thread_set_last_error(LAST_ERROR_SENTINEL);
    bool bad_selector = k32_GetStdHandle(0) == INVALID_HANDLE_VALUE &&
                        thread_last_error() == ERROR_INVALID_PARAMETER;

    thread_set_last_error(LAST_ERROR_SENTINEL);
    bad_selector = bad_selector && k32_GetStdHandle((DWORD) (-13)) == INVALID_HANDLE_VALUE &&
                   thread_last_error() == ERROR_INVALID_PARAMETER;

    qemu_test_check("stdhandle_bad_selector", bad_selector);

    /* 2 is the value a C runtime would try if it mistook a handle for a file
     * descriptor, so it is the one worth naming. */
    thread_set_last_error(LAST_ERROR_SENTINEL);
    bool bad_type =
        k32_GetFileType(2) == FILE_TYPE_UNKNOWN && thread_last_error() == ERROR_INVALID_HANDLE;

    thread_set_last_error(LAST_ERROR_SENTINEL);
    bad_type = bad_type && k32_GetFileType(output + 1) == FILE_TYPE_UNKNOWN &&
               thread_last_error() == ERROR_INVALID_HANDLE;

    qemu_test_check("filetype_bad_handle", bad_type);

    arguments->count = 0xFFFFFFFFU;
    thread_set_last_error(LAST_ERROR_SENTINEL);
    qemu_test_check("write_overlapped_rejected",
                    k32_WriteFile(output, arguments->text, sizeof(rejected_text) - 1,
                                  &arguments->count, &arguments->overlapped) == FALSE &&
                        thread_last_error() == ERROR_INVALID_PARAMETER);

    thread_set_last_error(LAST_ERROR_SENTINEL);
    qemu_test_check("write_null_written",
                    k32_WriteFile(output, arguments->text, sizeof(rejected_text) - 1, NULL, NULL) ==
                            FALSE &&
                        thread_last_error() == ERROR_INVALID_PARAMETER);

    thread_set_last_error(LAST_ERROR_SENTINEL);
    qemu_test_check("write_null_buffer",
                    k32_WriteFile(output, NULL, 4, &arguments->count, NULL) == FALSE &&
                        thread_last_error() == ERROR_INVALID_PARAMETER);

    /*
     * Three buffers the program could not read: the direct map, the kernel's
     * own image, and a committed page it made PAGE_NOACCESS. Each is refused
     * before the device sees a byte, which the log shows.
     */
    arguments->count = 0xFFFFFFFFU;
    qemu_test_check("write_bad_buffer",
                    write_is_noaccess(output, phys_to_virt(0x1000), &arguments->count) &&
                        write_is_noaccess(output, rejected_text, &arguments->count) &&
                        write_is_noaccess(output, memory->no_access, &arguments->count) &&
                        arguments->count == 0xFFFFFFFFU);

    qemu_test_check("write_count_not_writable",
                    write_is_noaccess(output, arguments->text, memory->read_only) &&
                        write_is_noaccess(output, arguments->text, (DWORD *) phys_to_virt(0x1000)));

    qemu_test_check("write_bad_handle", write_is_refused(memory, 2, ERROR_INVALID_HANDLE));
    qemu_test_check("write_stdin_denied", write_is_refused(memory, input, ERROR_ACCESS_DENIED));

    arguments->count = 0xFFFFFFFFU;
    thread_set_last_error(LAST_ERROR_SENTINEL);
    bool zero_bytes = k32_WriteFile(output, arguments->text, 0, &arguments->count, NULL) == TRUE &&
                      arguments->count == 0;

    qemu_test_check("write_zero_bytes", zero_bytes);

    /*
     * The contract sets a last error where it says so and nowhere else, so a
     * call that works has to leave an earlier error exactly as it found it.
     */
    qemu_test_check("write_keeps_last_error", thread_last_error() == LAST_ERROR_SENTINEL);
}

typedef struct
{
    const char *name;
    uint32_t bit;
} AppCheck;

/*
 * Turns the status a program terminated with into the checks it stands for. The
 * kernel cannot perform these checks itself -- they are about what the program
 * saw -- and it must not be able to forge them either, which is why the only
 * thing it does here is decode.
 *
 * A status without the signature is a program that did not reach its own end:
 * the reason is reported once, and every check it was to have made fails.
 */
static void report_app_checks(const AppCheck *checks, size_t count, uint32_t status)
{
    serial_write("DEBUG: app_status=");
    serial_write_hex8(status);
    serial_putc('\n');

    bool signed_off = APP_CHECKS_HAS_SIGNATURE(status);

    if (!signed_off) {
        qemu_test_fail("the application reported no verdict");
    }

    for (size_t index = 0; index < count; index++) {
        bool passed = signed_off && (APP_CHECKS_BITS(status) & checks[index].bit) != 0;

        qemu_test_check(checks[index].name, passed);
    }
}

/*
 * M9: the process metadata the historical C runtime reads while starting up.
 * The program validates every answer against the contract's own literals and
 * reports what it found; the harness separately asserts the values it printed,
 * so two independent channels have to agree before this suite passes.
 */
static void run_loaded_application(PhysRange stack, const AppCheck *checks, size_t checks_len)
{
    if (!run_program(stack)) {
        /*
         * A program that was stopped rather than terminating left no status, so
         * there is nothing to decode and nothing to credit it with.
         */
        report_app_checks(checks, checks_len, 0);
        return;
    }

    report_app_checks(checks, checks_len, process_exit_code());
}

static void run_self_checking_application(const SuiteContext *context, const AppCheck *checks,
                                          size_t checks_len)
{
    PhysRange stack;

    if (!start_program(context, &stack)) {
        report_app_checks(checks, checks_len, 0);
        return;
    }

    run_loaded_application(stack, checks, checks_len);
}

/*
 * The same, with the program named init, as the runtime kernel names the
 * one it boots (ADR-174), so that it may make init's calls.
 */
static void run_init_checking_application(const SuiteContext *context, const AppCheck *checks,
                                          size_t checks_len)
{
    PhysRange stack;

    if (!start_program(context, &stack)) {
        report_app_checks(checks, checks_len, 0);
        return;
    }

    init_services_set(process_id(process_current()));
    run_loaded_application(stack, checks, checks_len);
}

static void run_modules_checks(const SuiteContext *context)
{
    static const AppCheck modules_checks[] = {
        {"gmh_null", APP_MODULES_GMH_NULL},
        {"gmh_program", APP_MODULES_GMH_PROGRAM},
        {"gmh_name", APP_MODULES_GMH_NAME},
        {"gmh_no_extension", APP_MODULES_GMH_NO_EXTENSION},
        {"gmh_case", APP_MODULES_GMH_CASE},
        {"gmh_dependency", APP_MODULES_GMH_DEPENDENCY},
        {"gmh_missing", APP_MODULES_GMH_MISSING},
        {"gpa_ordinal", APP_MODULES_GPA_ORDINAL},
        {"gpa_missing", APP_MODULES_GPA_MISSING},
        {"gpa_bad_handle", APP_MODULES_GPA_BAD_HANDLE},
        {"gpa_kernel32", APP_MODULES_GPA_KERNEL32},
        {"filename_dll", APP_MODULES_FILENAME_DLL},
        {"modules_last_error", APP_MODULES_KEEPS_LAST_ERROR},
        {"stack_balance", APP_MODULES_STACK_BALANCE},
    };

    run_self_checking_application(context, modules_checks,
                                  sizeof(modules_checks) / sizeof(modules_checks[0]));
}

/*
 * The program frees everything it loaded, so afterwards only the DLL it
 * imports may still be there, and the range the chain's first DLL was loaded
 * into has to be unmapped again, not just forgotten.
 */
static void run_load_library_checks(const SuiteContext *context)
{
    static const AppCheck load_library_checks[] = {
        {"load_null", APP_LOADLIB_LOAD_NULL},
        {"load_missing", APP_LOADLIB_LOAD_MISSING},
        {"load_not_dll", APP_LOADLIB_LOAD_NOT_DLL},
        {"load_init_failed", APP_LOADLIB_LOAD_INIT_FAILED},
        {"load_attach", APP_LOADLIB_LOAD_ATTACH},
        {"load_twice_same", APP_LOADLIB_LOAD_TWICE_SAME},
        {"free_keeps_loaded", APP_LOADLIB_FREE_KEEPS_LOADED},
        {"free_unloads", APP_LOADLIB_FREE_UNLOADS},
        {"reload_after_free", APP_LOADLIB_RELOAD_AFTER_FREE},
        {"load_static_same", APP_LOADLIB_LOAD_STATIC_SAME},
        {"free_static_stays", APP_LOADLIB_FREE_STATIC_STAYS},
        {"free_bad", APP_LOADLIB_FREE_BAD},
        {"load_kernel32", APP_LOADLIB_LOAD_KERNEL32},
        {"load_many", APP_LOADLIB_LOAD_MANY},
        {"free_by_thread", APP_LOADLIB_FREE_BY_THREAD},
        {"stack_balance", APP_LOADLIB_STACK_BALANCE},
    };

    run_self_checking_application(context, load_library_checks,
                                  sizeof(load_library_checks) / sizeof(load_library_checks[0]));

    check_memory_returned(context);

    const ModuleRegistry *registry = process_modules();
    const Module *remaining = modules_in_order(registry, 0);

    qemu_test_check("dll_unmapped",
                    remaining != NULL && strcmp(remaining->name, "LIBB.DLL") == 0 &&
                        modules_in_order(registry, 1) == NULL &&
                        regions_lookup(process_memory(), DLL_PREFERRED_BASE) == NULL &&
                        !vm_lookup(process_space(), DLL_PREFERRED_BASE, NULL, NULL));
}

static void run_metadata_checks(const SuiteContext *context)
{
    static const AppCheck metadata_checks[] = {
        {"command_line", APP_META_COMMAND_LINE},
        {"module_name", APP_META_MODULE_NAME},
        {"environment", APP_META_ENVIRONMENT},
        {"startup_info", APP_META_STARTUP_INFO},
        {"getversion", APP_META_GETVERSION},
        {"last_error", APP_META_LAST_ERROR},
        {"module_truncated", APP_META_MODULE_TRUNCATED},
        {"module_invalid", APP_META_MODULE_INVALID},
        {"stack_balance", APP_META_STACK_BALANCE},
    };
    const size_t metadata_checks_len = sizeof(metadata_checks) / sizeof(metadata_checks[0]);

    run_self_checking_application(context, metadata_checks, metadata_checks_len);

    /*
     * The program was handed both pointers, so both have to be in its own
     * memory, in one page it may write, and nowhere the kernel keeps its own
     * data (ADR-057).
     */
    uint32_t command_line = (uint32_t) (uintptr_t) k32_GetCommandLineA();
    uint32_t environment = (uint32_t) (uintptr_t) k32_GetEnvironmentStrings();
    uint32_t flags = 0;

    qemu_test_check("process_params_in_arena",
                    command_line == PROCESS_PARAMETERS_BASE && environment > command_line &&
                        environment < PROCESS_PARAMETERS_BASE + VM_PAGE_SIZE &&
                        vm_lookup(process_space(), command_line, NULL, &flags) &&
                        flags == (VmPagePresent | VmPageWritable | VmPageUser));

    /* What the startup code runs from is the program's to read, not to rewrite. */
    qemu_test_check("startup_block_read_only",
                    vm_lookup(process_space(), USER_STARTUP_BLOCK, NULL, &flags) &&
                        flags == (VmPagePresent | VmPageUser));
}

/*
 * M10: the code page answers the historical C runtime asks for while starting
 * up. Same shape as the metadata suite, and for the same reason: the program is
 * the only party that can see what it was handed.
 */
static void run_nls_checks(const SuiteContext *context)
{
    static const AppCheck nls_checks[] = {
        {"acp_1252", APP_NLS_ACP},
        {"oemcp_437", APP_NLS_OEMCP},
        {"cpinfo_acp", APP_NLS_CPINFO_ACP},
        {"cpinfo_oem", APP_NLS_CPINFO_OEM},
        {"cpinfo_normalized", APP_NLS_CPINFO_NORMALIZED},
        {"cpinfo_unsupported", APP_NLS_CPINFO_UNSUPPORTED},
        {"cpinfo_null", APP_NLS_CPINFO_NULL},
        {"nls_last_error", APP_NLS_LAST_ERROR},
        {"stack_balance", APP_NLS_STACK_BALANCE},
    };
    const size_t nls_checks_len = sizeof(nls_checks) / sizeof(nls_checks[0]);

    run_self_checking_application(context, nls_checks, nls_checks_len);
}

/*
 * The import table Matt Pietrek lists for the Visual C++ 2.0 main(){} example,
 * written out here rather than taken from KERNEL32_EXPORTS. What M13 asks is
 * whether the registry covers this list, and a check stated in terms of the
 * registry would agree with it whatever it contained. One name per line keeps
 * the article's order readable, which clang-format would pack into columns.
 */
/* clang-format off */
static const char *const historical_imports[] = {
    "GetCPInfo",
    "GetCommandLineA",
    "GetVersion",
    "ExitProcess",
    "RtlUnwind",
    "UnhandledExceptionFilter",
    "GetModuleFileNameA",
    "GetACP",
    "GetOEMCP",
    "GetEnvironmentStrings",
    "GetStdHandle",
    "GetFileType",
    "GetStartupInfoA",
    "VirtualFree",
    "VirtualAlloc",
    "WriteFile",
    "GetLastError",
};
/* clang-format on */

#define HISTORICAL_IMPORTS_LEN (sizeof(historical_imports) / sizeof(historical_imports[0]))

/* The longest list any suite holds an image to; M15 needs twenty-two. */
#define IMPORT_SET_CAPACITY 32

_Static_assert(HISTORICAL_IMPORTS_LEN <= IMPORT_SET_CAPACITY,
               "the historical import list does not fit an import set");

static size_t import_set_index(const char *const *names, size_t count, const char *name)
{
    for (size_t index = 0; index < count; index++) {
        if (strcmp(names[index], name) == 0) {
            return index;
        }
    }

    return count;
}

static uint32_t image_u32(uint32_t rva)
{
    uint32_t value;

    memcpy(&value, win32_bytes(process_loaded_image()->image.base + rva), sizeof(value));

    return value;
}

static const char *image_text(uint32_t rva)
{
    return (const char *) win32_bytes(process_loaded_image()->image.base + rva);
}

/*
 * Walks the mapped import table by name, which the loader has already
 * validated, so every string read here is known to be terminated inside the
 * image. Each name is reported as it is read and then held to the list: one
 * DLL, every name on the list exactly once, and each IAT slot patched with
 * that name's own thunk, which no other slot shares.
 */
static bool import_set_matches(const char *const *names, size_t count)
{
    const PeHeaders *headers = &process_loaded_image()->headers;
    IMAGE_DATA_DIRECTORY directory = headers->data_directory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    uint32_t addresses[IMPORT_SET_CAPACITY];
    bool seen[IMPORT_SET_CAPACITY] = {false};
    size_t found = 0;
    bool matches = true;

    if (count > IMPORT_SET_CAPACITY) {
        return false;
    }

    if (directory.VirtualAddress == 0) {
        return false;
    }

    uint32_t descriptor = directory.VirtualAddress;

    if (image_u32(descriptor + PE_IMPORT_FIRST_THUNK_OFFSET) == 0 ||
        image_u32(descriptor + PE_IMPORT_DESCRIPTOR_SIZE + PE_IMPORT_FIRST_THUNK_OFFSET) != 0) {
        return false;
    }

    if (libk_strcasecmp(image_text(image_u32(descriptor + PE_IMPORT_NAME_OFFSET)),
                        PE_SUPPORTED_DLL_NAME) != 0) {
        return false;
    }

    /* The name table, not the IAT: the IAT holds addresses by now. */
    uint32_t lookup = image_u32(descriptor + PE_IMPORT_ORIGINAL_FIRST_THUNK_OFFSET);
    uint32_t iat = image_u32(descriptor + PE_IMPORT_FIRST_THUNK_OFFSET);

    if (lookup == 0) {
        return false;
    }

    for (uint32_t slot = 0;; slot++) {
        uint32_t entry = image_u32(lookup + slot * PE_THUNK_SIZE);

        if (entry == 0) {
            break;
        }

        if ((entry & IMAGE_ORDINAL_FLAG32) != 0) {
            return false;
        }

        const char *name = image_text(entry + PE_IMPORT_BY_NAME_NAME_OFFSET);

        serial_write("IMPORT: " PE_SUPPORTED_DLL_NAME "!");
        serial_write_line(name);

        size_t index = import_set_index(names, count, name);
        uint32_t address = image_u32(iat + slot * PE_THUNK_SIZE);
        uint32_t thunk;

        if (index == count || seen[index] || !k32_thunk_of(name, &thunk) || address != thunk) {
            matches = false;
            continue;
        }

        for (size_t other = 0; other < count; other++) {
            if (seen[other] && addresses[other] == address) {
                matches = false;
            }
        }

        seen[index] = true;
        addresses[index] = address;
        found++;
    }

    return matches && found == count;
}

/*
 * M13: the whole historical import set resolves before the program is entered.
 * The verdict is given first and only then does the program run, so a failure
 * to resolve can never be mistaken for a failure to execute.
 */
static void run_historical_import_checks(const SuiteContext *context)
{
    PhysRange stack;

    if (!start_program(context, &stack)) {
        qemu_test_check("historical_import_set", false);
        return;
    }

    qemu_test_check("historical_import_set",
                    import_set_matches(historical_imports, HISTORICAL_IMPORTS_LEN));

    if (!run_program(stack)) {
        qemu_test_check("exit_code", false);
        return;
    }

    /* The program exits zero only if all seventeen slots were distinct. */
    qemu_test_check("exit_code", process_exit_code() == 0);
}

/*
 * The handle entry points the Visual C++ 2.0 printf program imports but never
 * reaches on a clean run (ADR-039, ADR-040). The program is the only party that
 * can see what each call left behind in its own variables and in last error.
 */
static void run_handles_checks(const SuiteContext *context)
{
    static const AppCheck handles_checks[] = {
        {"close_bad", APP_HANDLES_CLOSE_BAD},
        {"close_std_stale", APP_HANDLES_CLOSE_STD_STALE},
        {"close_twice", APP_HANDLES_CLOSE_TWICE},
        {"setstd_bad_selector", APP_HANDLES_SETSTD_BAD_SELECTOR},
        {"setstd_redirect", APP_HANDLES_SETSTD_REDIRECT},
        {"setstd_unvalidated", APP_HANDLES_SETSTD_UNVALIDATED},
        {"flush_output", APP_HANDLES_FLUSH_OUTPUT},
        {"flush_input_denied", APP_HANDLES_FLUSH_INPUT_DENIED},
        {"flush_bad", APP_HANDLES_FLUSH_BAD},
        {"seek_char_refused", APP_HANDLES_SEEK_CHAR},
        {"seek_bad", APP_HANDLES_SEEK_BAD},
        {"handles_last_error", APP_HANDLES_KEEPS_LAST_ERROR},
        {"stack_balance", APP_HANDLES_STACK_BALANCE},
    };
    const size_t handles_checks_len = sizeof(handles_checks) / sizeof(handles_checks[0]);

    run_self_checking_application(context, handles_checks, handles_checks_len);
}

/*
 * WideCharToMultiByte, which the Visual C++ 2.0 printf program imports for
 * wctomb (ADR-041). Whether anything was written past where it should stop is
 * only visible from the program's own buffers.
 */
static void run_widechar_checks(const SuiteContext *context)
{
    static const AppCheck widechar_checks[] = {
        {"wctomb_ascii", APP_WCTMB_ASCII},
        {"wctomb_size_query", APP_WCTMB_SIZE_QUERY},
        {"wctomb_terminator", APP_WCTMB_TERMINATOR},
        {"wctomb_insufficient", APP_WCTMB_INSUFFICIENT},
        {"wctomb_default_char", APP_WCTMB_DEFAULT_CHAR},
        {"wctomb_custom_default", APP_WCTMB_CUSTOM_DEFAULT},
        {"wctomb_cp1252", APP_WCTMB_CP1252},
        {"wctomb_cp437", APP_WCTMB_CP437},
        {"wctomb_bad_codepage", APP_WCTMB_BAD_CODEPAGE},
        {"wctomb_bad_flags", APP_WCTMB_BAD_FLAGS},
        {"wctomb_accepted_flags", APP_WCTMB_ACCEPTED_FLAGS},
        {"wctomb_bad_buffers", APP_WCTMB_BAD_BUFFERS},
        {"wctomb_last_error", APP_WCTMB_LAST_ERROR},
        {"stack_balance", APP_WCTMB_STACK_BALANCE},
        {"mbtowc", APP_MBTOWC},
        {"compare_string", APP_COMPARE_STRING},
    };
    const size_t widechar_checks_len = sizeof(widechar_checks) / sizeof(widechar_checks[0]);

    run_self_checking_application(context, widechar_checks, widechar_checks_len);
}

/*
 * What the preserved programs' CRT does before main() that the kernel can see
 * afterwards. An empty main() leaves no other trace but its exit status, and
 * the memory that its runtime reserves for a heap before it. Nothing releases
 * a reservation at exit (ADR-032), so it is still there to count. The stack is
 * a reservation too, and is not counted.
 */
static size_t program_reservation_count(PhysRange stack)
{
    const RegionMap *map = process_memory();
    size_t count = 0;

    for (size_t index = 0; index < map->regions_capacity; index++) {
        const Region *region = &map->regions[index];

        if (region->used && region->kind == RegionReservation && region->range.base != stack.base) {
            count++;
        }
    }

    return count;
}

/*
 * M14 and M15: a program exactly as Visual C++ 2.0 linked it (ADR-038). The
 * import table is held to the suite's own list before entry, so a program that
 * would need something the kernel lacks is named before it runs rather than
 * found out part way through its CRT.
 */
static void run_crt_checks(const SuiteContext *context, const char *const *imports,
                           size_t imports_len)
{
    PhysRange stack;

    if (!start_program(context, &stack)) {
        qemu_test_check("crt_import_set", false);
        return;
    }

    qemu_test_check("crt_import_set", import_set_matches(imports, imports_len));

    serial_write("DEBUG: app_entry=");
    serial_write_hex8(process_loaded_image()->entry_point);
    serial_putc('\n');

    if (!run_program(stack)) {
        qemu_test_check("exit_code", false);
        return;
    }

    /* Both programs return 0 from main(), and exit() hands that to ExitProcess. */
    qemu_test_check("exit_code", process_exit_code() == 0);

    size_t reservations = program_reservation_count(stack);

    serial_write("DEBUG: crt_reservations=");
    serial_write_dec(reservations);
    serial_putc('\n');

    qemu_test_check("crt_heap_reserved", reservations > 0);
}

/*
 * The empty program imports exactly what Pietrek lists for main(){}, which is
 * what M13 already holds the registry to, so it is held to the same list.
 */
static void run_crt_empty_main_checks(const SuiteContext *context)
{
    run_crt_checks(context, historical_imports, HISTORICAL_IMPORTS_LEN);
}

/*
 * What the preserved printf program imports, as its own import table lists it:
 * the seventeen, and five more that its stdio brings along. Written out whole
 * rather than built from the historical list, so a name that went missing from
 * either half would show here. One per line, as above.
 */
/* clang-format off */
static const char *const vc2_hello_imports[] = {
    "GetCPInfo",
    "GetCommandLineA",
    "GetVersion",
    "ExitProcess",
    "RtlUnwind",
    "UnhandledExceptionFilter",
    "GetModuleFileNameA",
    "GetACP",
    "GetOEMCP",
    "GetEnvironmentStrings",
    "GetStdHandle",
    "GetFileType",
    "GetStartupInfoA",
    "VirtualFree",
    "VirtualAlloc",
    "WriteFile",
    "GetLastError",
    "WideCharToMultiByte",
    "FlushFileBuffers",
    "SetFilePointer",
    "SetStdHandle",
    "CloseHandle",
};
/* clang-format on */

#define VC2_HELLO_IMPORTS_LEN (sizeof(vc2_hello_imports) / sizeof(vc2_hello_imports[0]))

_Static_assert(VC2_HELLO_IMPORTS_LEN <= IMPORT_SET_CAPACITY,
               "the printf program's import list does not fit an import set");

static void run_crt_hello_checks(const SuiteContext *context)
{
    run_crt_checks(context, vc2_hello_imports, VC2_HELLO_IMPORTS_LEN);
}

/*
 * M11: the region allocator, judged by a program that reserves, commits, dirties
 * and frees its own memory. Whether the image was registered is the one thing
 * here the program cannot see, so the kernel checks that itself.
 *
 * A committed page is the program's own, writable, and backed by a frame of its
 * own: a frame at the page's own address would be the physical placement
 * TG11 removed, and for this program's reservations it never is (ADR-054).
 */
static bool is_page_committed(uint32_t address)
{
    uint32_t pa;
    uint32_t flags;

    return vm_lookup(process_space(), address, &pa, &flags) && pa != address &&
           flags == (VmPagePresent | VmPageWritable | VmPageUser);
}

static bool is_page_unmapped(uint32_t address)
{
    return !vm_lookup(process_space(), address, NULL, NULL);
}

/*
 * Only committed pages are mapped, and every frame and page table taken for
 * them is given back with the reservation (ADR-054).
 */
static bool is_win32_mapping_exact(const SuiteContext *context)
{
    size_t frames = frame_free_count(context->allocator);
    uint32_t base = (uint32_t) (uintptr_t) k32_VirtualAlloc(NULL, 3 * REGIONS_PAGE_SIZE,
                                                            MEM_RESERVE, PAGE_NOACCESS);
    uint32_t middle = base + REGIONS_PAGE_SIZE;
    uint32_t last = base + 2 * REGIONS_PAGE_SIZE;

    if (base == 0) {
        return false;
    }

    bool reserved = is_page_unmapped(base) && is_page_unmapped(middle) && is_page_unmapped(last);
    bool committed =
        k32_VirtualAlloc((void *) (uintptr_t) middle, 1, MEM_COMMIT, PAGE_READWRITE) != NULL &&
        is_page_committed(middle) && is_page_unmapped(base) && is_page_unmapped(last);
    bool decommitted =
        k32_VirtualFree((void *) (uintptr_t) middle, 1, MEM_DECOMMIT) && is_page_unmapped(middle);
    bool recommitted = k32_VirtualAlloc((void *) (uintptr_t) base, 3 * REGIONS_PAGE_SIZE,
                                        MEM_COMMIT, PAGE_READWRITE) != NULL &&
                       is_page_committed(base) && is_page_committed(last);
    bool released = k32_VirtualFree((void *) (uintptr_t) base, 0, MEM_RELEASE) &&
                    is_page_unmapped(base) && is_page_unmapped(middle) && is_page_unmapped(last);

    return reserved && committed && decommitted && recommitted && released &&
           frame_free_count(context->allocator) == frames;
}

static void run_virtual_alloc_checks(const SuiteContext *context)
{
    static const AppCheck memory_checks[] = {
        {"reserve", APP_MEM_RESERVE},
        {"commit", APP_MEM_COMMIT},
        {"zero_fill", APP_MEM_ZERO_FILL},
        {"release", APP_MEM_RELEASE},
        {"realloc_after_release", APP_MEM_REALLOC_AFTER_RELEASE},
        {"decommit", APP_MEM_DECOMMIT},
        {"recommit_keeps_data", APP_MEM_RECOMMIT_KEEPS_DATA},
        {"zero_size", APP_MEM_ZERO_SIZE},
        {"bad_protection", APP_MEM_BAD_PROTECTION},
        {"release_nonzero_size", APP_MEM_RELEASE_NONZERO_SIZE},
        {"release_not_base", APP_MEM_RELEASE_NOT_BASE},
        {"commit_incompatible", APP_MEM_COMMIT_INCOMPATIBLE},
        {"out_of_memory", APP_MEM_OUT_OF_MEMORY},
        {"stack_balance", APP_MEM_STACK_BALANCE},
        {"noaccess_reserve", APP_MEM_NOACCESS_RESERVE},
        {"many_regions", APP_MEM_MANY},
    };
    const size_t memory_checks_len = sizeof(memory_checks) / sizeof(memory_checks[0]);

    run_self_checking_application(context, memory_checks, memory_checks_len);

    const Region *image = regions_lookup(process_memory(), process_loaded_image()->image.base);

    qemu_test_check("image_registered",
                    image != NULL && image->kind == RegionImage &&
                        image->range.base == process_loaded_image()->image.base &&
                        image->range.size == process_loaded_image()->image.size);
    qemu_test_check("win32_mapped", is_win32_mapping_exact(context));
}

/*
 * What a page left behind by the TG11 program is in the page tables: present
 * or not, writable or not, and the program's own either way (ADR-055).
 */
static bool is_left_behind_page(uint32_t page, uint32_t expected_flags)
{
    uint32_t flags;

    return vm_lookup(process_space(), APP_VPROT_LEFT_BEHIND + page * VM_PAGE_SIZE, NULL, &flags) &&
           flags == expected_flags;
}

/*
 * A page with no access is not present, and still holds the frame with what
 * the program wrote in it, read here through the direct map.
 */
static bool is_no_access_page_held(void)
{
    uint32_t pa;
    uint32_t pattern;

    if (!is_left_behind_page(1, VmPageNoAccess | VmPageUser) ||
        !vm_lookup(process_space(), APP_VPROT_LEFT_BEHIND + VM_PAGE_SIZE, &pa, NULL)) {
        return false;
    }

    memcpy(&pattern, phys_to_virt(pa), sizeof(pattern));

    return pattern == APP_VPROT_PATTERN;
}

static void run_vprotect_checks(const SuiteContext *context)
{
    static const AppCheck vprotect_checks[] = {
        {"protect_readonly", APP_VPROT_READONLY},
        {"protect_restore", APP_VPROT_RESTORE},
        {"protect_noaccess_keeps", APP_VPROT_NOACCESS_KEEPS},
        {"protect_refusals", APP_VPROT_REFUSALS},
        {"query_committed", APP_VQ_COMMITTED},
        {"query_split", APP_VQ_SPLIT},
        {"query_reserved", APP_VQ_RESERVED},
        {"query_free", APP_VQ_FREE},
        {"query_image", APP_VQ_IMAGE},
        {"query_noaccess", APP_VQ_NOACCESS},
        {"query_refusals", APP_VQ_REFUSALS},
        {"vprotect_last_error", APP_VPROT_LAST_ERROR},
        {"stack_balance", APP_VPROT_STACK_BALANCE},
    };
    const size_t vprotect_checks_len = sizeof(vprotect_checks) / sizeof(vprotect_checks[0]);

    run_self_checking_application(context, vprotect_checks, vprotect_checks_len);

    qemu_test_check("readonly_pte", is_left_behind_page(0, VmPagePresent | VmPageUser));
    qemu_test_check("noaccess_pte", is_no_access_page_held());
    qemu_test_check("readwrite_pte",
                    is_left_behind_page(2, VmPagePresent | VmPageWritable | VmPageUser));
}

static SIZE_T reserved_bytes(const RegionMap *map)
{
    SIZE_T total = 0;

    for (size_t i = 0; i < map->regions_capacity; i++) {
        if (map->regions[i].used) {
            total += map->regions[i].range.size;
        }
    }

    return total;
}

/*
 * The program's last reading, held to the kernel's own figures. It was the
 * last thing the program did, and exiting takes no memory, so nothing has moved
 * since. The load is recomputed from the figures, not trusted.
 */
static void check_memory_status(const SuiteContext *context)
{
    MEMORYSTATUS status;
    SIZE_T arena = VM_SHARED_BASE - VM_USER_BASE;

    memcpy(&status, win32_bytes(APP_SYSINFO_LEFT_BEHIND), sizeof(status));

    serial_write("DEBUG: memstatus_total_kib=");
    serial_write_dec(status.dwTotalPhys / 1024);
    serial_write(" avail_kib=");
    serial_write_dec(status.dwAvailPhys / 1024);
    serial_write(" load=");
    serial_write_dec(status.dwMemoryLoad);
    serial_putc('\n');

    uint32_t total_kib = status.dwTotalPhys / 1024;
    uint32_t used_kib = total_kib - status.dwAvailPhys / 1024;

    qemu_test_check("memstatus_total",
                    status.dwLength == sizeof(status) &&
                        status.dwTotalPhys == phys_usable_bytes(context->allocator));
    qemu_test_check("memstatus_avail",
                    status.dwAvailPhys == frame_free_count(context->allocator) * VM_PAGE_SIZE &&
                        status.dwMemoryLoad == used_kib * 100 / total_kib);
    qemu_test_check("memstatus_virtual",
                    status.dwTotalVirtual == arena &&
                        status.dwAvailVirtual == arena - reserved_bytes(process_memory()));
}

static void run_heap_checks(const SuiteContext *context)
{
    static const AppCheck heap_checks[] = {
        {"heap_handle", APP_HEAP_HANDLE},     {"heap_sizes", APP_HEAP_SIZES},
        {"heap_reuse", APP_HEAP_REUSE},       {"heap_zero", APP_HEAP_ZERO},
        {"heap_realloc", APP_HEAP_REALLOC},   {"heap_big", APP_HEAP_BIG},
        {"heap_refusals", APP_HEAP_REFUSALS}, {"heap_header", APP_HEAP_HEADER},
        {"heap_threads", APP_HEAP_THREADS},   {"stack_balance", APP_HEAP_STACK_BALANCE},
    };

    run_self_checking_application(context, heap_checks,
                                  sizeof(heap_checks) / sizeof(heap_checks[0]));
}

static void run_global_checks(const SuiteContext *context)
{
    static const AppCheck global_checks[] = {
        {"global_fixed", APP_GLOBAL_FIXED},       {"global_moveable", APP_GLOBAL_MOVEABLE},
        {"global_realloc", APP_GLOBAL_REALLOC},   {"global_discarded", APP_GLOBAL_DISCARDED},
        {"global_refusals", APP_GLOBAL_REFUSALS}, {"global_local", APP_GLOBAL_LOCAL},
        {"global_compact", APP_GLOBAL_COMPACT},   {"stack_balance", APP_GLOBAL_STACK_BALANCE},
        {"global_grown", APP_GLOBAL_GROWN},
    };

    run_self_checking_application(context, global_checks,
                                  sizeof(global_checks) / sizeof(global_checks[0]));
}

static void run_sysinfo_checks(const SuiteContext *context)
{
    static const AppCheck sysinfo_checks[] = {
        {"sysinfo_page_size", APP_SYS_PAGE_SIZE}, {"sysinfo_granularity", APP_SYS_GRANULARITY},
        {"sysinfo_addresses", APP_SYS_ADDRESSES}, {"sysinfo_processor", APP_SYS_PROCESSOR},
        {"memstatus_length", APP_MEMST_LENGTH},   {"memstatus_consistent", APP_MEMST_CONSISTENT},
        {"memstatus_tracks", APP_MEMST_TRACKS},   {"stack_balance", APP_SYS_STACK_BALANCE},
    };
    const size_t sysinfo_checks_len = sizeof(sysinfo_checks) / sizeof(sysinfo_checks[0]);

    run_self_checking_application(context, sysinfo_checks, sysinfo_checks_len);

    if (regions_lookup(process_memory(), APP_SYSINFO_LEFT_BEHIND) == NULL) {
        qemu_test_check("memstatus_total", false);
        return;
    }

    check_memory_status(context);
}

/*
 * M12: the registration code a compiler emits around every __try, run by a real
 * program against the real FS selector. Only the program can see FS as it sees
 * it, so the checks are its own.
 */
static void run_seh_checks(const SuiteContext *context)
{
    static const AppCheck seh_checks[] = {
        {"fs_initial", APP_SEH_FS_INITIAL},
        {"seh_push", APP_SEH_PUSH},
        {"seh_restore", APP_SEH_RESTORE},
        {"stack_bounds", APP_SEH_STACK_BOUNDS},
        {"last_error_slot", APP_SEH_LAST_ERROR_SLOT},
        {"unhandled_filter", APP_SEH_UNHANDLED_FILTER},
        {"stack_balance", APP_SEH_STACK_BALANCE},
    };
    const size_t seh_checks_len = sizeof(seh_checks) / sizeof(seh_checks[0]);

    run_self_checking_application(context, seh_checks, seh_checks_len);
}

/*
 * ADR-247: RaiseException's dispatch through the program's own frames. Only
 * the program sees what its handlers were handed, so the checks are its own.
 */
static void run_seh_dispatch_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"record", APP_SEHD_RECORD},
        {"context", APP_SEHD_CONTEXT},
        {"return", APP_SEHD_RETURN},
        {"resume", APP_SEHD_RESUME},
        {"search_order", APP_SEHD_SEARCH_ORDER},
        {"nested", APP_SEHD_NESTED},
        {"arguments", APP_SEHD_ARGUMENTS},
        {"chain_kept", APP_SEHD_CHAIN_KEPT},
        {"stack_balance", APP_SEHD_STACK_BALANCE},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/*
 * ADR-264: a handler's CONTEXT gone on from through the kernel, its segment
 * registers and flags settled as a program may run with them.
 */
static void run_seh_continue_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"moved", APP_SEHC_MOVED},
        {"segments", APP_SEHC_SEGMENTS},
        {"flags", APP_SEHC_FLAGS},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/*
 * ADR-263: KERNEL32's base frame at the head of every thread's chain, and
 * UnhandledExceptionFilter answering as the program's filter does.
 */
static void run_seh_top_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"base_frame", APP_SEHT_BASE_FRAME},
        {"filter_continues", APP_SEHT_FILTER_CONTINUES},
        {"filter_executes", APP_SEHT_FILTER_EXECUTES},
        {"filter_passes", APP_SEHT_FILTER_PASSES},
        {"thread_base_frame", APP_SEHT_THREAD_BASE_FRAME},
        {"top_words", APP_SEHT_TOP_WORDS},
        {"thread_top_words", APP_SEHT_THREAD_TOP_WORDS},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* ADR-265: faults in ring 3 offered to the program's own frames, and gone on from. */
static void run_fault_seh_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"fault_write", APP_FSEH_WRITE},     {"fault_read", APP_FSEH_READ},
        {"fault_divide", APP_FSEH_DIVIDE},   {"fault_invalid", APP_FSEH_INVALID},
        {"fault_context", APP_FSEH_CONTEXT}, {"fault_breakpoint", APP_FSEH_BREAKPOINT},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* ADR-251: our OLEDLG.DLL, its ordinals and its boxes, none built. */
static void run_ole_dialogs_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dialogs_ordinals", APP_OLE_DIALOGS_ORDINALS},
        {"dialogs_cancelled", APP_OLE_DIALOGS_CANCELLED},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* ADR-251: our OLEAUT32.DLL's BSTRs, VARIANTs and error objects. */
static void run_ole_automation_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"bstr", APP_OLE_AUTO_BSTR},
        {"variant", APP_OLE_AUTO_VARIANT},
        {"variant_by_reference", APP_OLE_AUTO_BY_REFERENCE},
        {"error_info", APP_OLE_AUTO_ERROR_INFO},
        {"automation_stub", APP_OLE_AUTO_STUB},
        {"automation_ordinals", APP_OLE_AUTO_ORDINALS},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* ADR-251: monikers, the running object table, advise holders and drop targets. */
/* ADR-258: a drag within one process, dropped, cancelled and let go where no target is. */
static void run_ole_drag_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"drag_dropped", APP_OLE_DRAG_DROPPED},
        {"drag_cancelled", APP_OLE_DRAG_CANCELLED},
        {"drag_nowhere", APP_OLE_DRAG_NOWHERE},
        {"drag_other", APP_OLE_DRAG_OTHER},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

static void run_ole_objects_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"monikers", APP_OLE_OBJECTS_MONIKERS},
        {"running_table", APP_OLE_OBJECTS_RUNNING_TABLE},
        {"bind_context", APP_OLE_OBJECTS_BIND_CONTEXT},
        {"ole_advise_holder", APP_OLE_OBJECTS_OLE_HOLDER},
        {"data_advise_holder", APP_OLE_OBJECTS_DATA_HOLDER},
        {"drop_target", APP_OLE_OBJECTS_DROP_TARGET},
        {"running_state", APP_OLE_OBJECTS_RUNNING_STATE},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* ADR-251: our OLE32.DLL's storages in memory. */
static void run_ole_storage_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"storage_made", APP_OLE_STORAGE_MADE},
        {"storage_names", APP_OLE_STORAGE_NAMES},
        {"storage_enumerated", APP_OLE_STORAGE_ENUMERATED},
        {"storage_renamed", APP_OLE_STORAGE_RENAMED},
        {"storage_class", APP_OLE_STORAGE_CLASS},
        {"storage_user_type", APP_OLE_STORAGE_USER_TYPE},
        {"storage_convert", APP_OLE_STORAGE_CONVERT},
        {"storage_copied", APP_OLE_STORAGE_COPIED},
        {"storage_moved", APP_OLE_STORAGE_MOVED},
        {"storage_reopened", APP_OLE_STORAGE_REOPENED},
        {"storage_temporary", APP_OLE_STORAGE_TEMPORARY},
        {"storage_temporary_refused", APP_OLE_STORAGE_TEMPORARY_REFUSED},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* ADR-251: our OLE32.DLL's streams and lock bytes over Global memory. */
static void run_ole_memory_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"stream_written", APP_OLE_MEMORY_WRITTEN}, {"stream_read", APP_OLE_MEMORY_READ},
        {"stream_resized", APP_OLE_MEMORY_RESIZED}, {"stream_cloned", APP_OLE_MEMORY_CLONED},
        {"own_block", APP_OLE_MEMORY_OWN_BLOCK},    {"copied_to", APP_OLE_MEMORY_COPIED},
        {"own_block_left", APP_OLE_MEMORY_LEFT},    {"lock_bytes", APP_OLE_MEMORY_LOCK_BYTES},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* ADR-251: our OLE32.DLL's data copied by its format and media freed by their kind. */
static void run_ole_data_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"data_block", APP_OLE_DATA_BLOCK},       {"data_bitmap", APP_OLE_DATA_BITMAP},
        {"data_palette", APP_OLE_DATA_PALETTE},   {"data_picture", APP_OLE_DATA_PICTURE},
        {"data_released", APP_OLE_DATA_RELEASED}, {"data_held", APP_OLE_DATA_HELD},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* ADR-251: our OLE32.DLL's class objects within one process. */
static void run_ole_classes_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"registered", APP_OLE_CLASSES_REGISTERED},
        {"found", APP_OLE_CLASSES_FOUND},
        {"created", APP_OLE_CLASSES_CREATED},
        {"single_use", APP_OLE_CLASSES_SINGLE_USE},
        {"revoked", APP_OLE_CLASSES_REVOKED},
        {"external_locks", APP_OLE_CLASSES_LOCKS},
        {"message_filter", APP_OLE_CLASSES_FILTER},
        {"load_library", APP_OLE_CLASSES_LIBRARY},
        {"is_accelerator", APP_OLE_CLASSES_ACCELERATOR},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* ADR-251: our OLE32.DLL's GUIDs as text, and classes in the registry. */
static void run_ole_guids_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"guids_written", APP_OLE_GUIDS_WRITTEN}, {"guids_read", APP_OLE_GUIDS_READ},
        {"guids_refused", APP_OLE_GUIDS_REFUSED}, {"prog_id", APP_OLE_GUIDS_PROG_ID},
        {"user_type", APP_OLE_GUIDS_USER_TYPE},   {"misc_status", APP_OLE_GUIDS_MISC_STATUS},
        {"treat_as", APP_OLE_GUIDS_TREAT_AS},     {"guids_made", APP_OLE_GUIDS_MADE},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* ADR-251: the OLE32 calls RICHED32 and Windows 95's OLEDLG ask, and a stub. */
static void run_ole_wordpad_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"ole_wordpad_ole1", APP_OLE_WORDPAD_OLE1},
        {"ole_wordpad_interface", APP_OLE_WORDPAD_INTERFACE},
        {"ole_wordpad_stub", APP_OLE_WORDPAD_STUB},
        {"ole_wordpad_create", APP_OLE_WORDPAD_CREATE},
        {"ole_wordpad_link", APP_OLE_WORDPAD_LINK},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* The ring-3 DLLs' suites below read files on C: and are judged with their volumes. */
static void run_volume_checks(const SuiteContext *context, const AppCheck *checks,
                              size_t checks_len, uint32_t components, bool server_ends);

/* ADR-251: our OLE32.DLL's start, its task allocator and a stub. */
static void run_ole_init_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"init_counts", APP_OLE_INIT_COUNTS}, {"init_thread", APP_OLE_INIT_THREAD},
        {"task_malloc", APP_OLE_INIT_MALLOC}, {"task_memory", APP_OLE_INIT_TASK_MEMORY},
        {"stub_answer", APP_OLE_INIT_STUB},   {"stack_balance", APP_OLE_INIT_STACK_BALANCE},
        {"init_com", APP_OLE_INIT_COM},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* ADR-289: the shell's link class in our OLE32.DLL, its links written and read on C:. */
static void run_ole_shell_link_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"shell_link_made", APP_SHELL_LINK_MADE},
        {"shell_link_bytes", APP_SHELL_LINK_BYTES},
        {"shell_link_loaded", APP_SHELL_LINK_LOADED},
        {"shell_link_resolve", APP_SHELL_LINK_RESOLVE},
        {"shell_link_refused", APP_SHELL_LINK_REFUSED},
        {"shell_link_server", APP_SHELL_LINK_SERVER},
        {"shell_link_description", APP_SHELL_LINK_DESCRIPTION},
        {"shell_link_dot", APP_SHELL_LINK_DOT},
        {"shell_link_no_working", APP_SHELL_LINK_NO_WORKING},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/* ADR-251: our WINSPOOL.DRV, loaded from its file, answering with no printer. */
static void run_winspool_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"open", APP_WINSPOOL_OPEN},
        {"close_properties", APP_WINSPOOL_CLOSE_PROPERTIES},
        {"stack_balance", APP_WINSPOOL_STACK_BALANCE},
        {"enum", APP_WINSPOOL_ENUM},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* ADR-290: our VERSION.DLL reading version information from files on C:. */
static void run_version_info_suite(const SuiteContext *context)
{
    static const AppCheck version_checks[] = {
        {"version_size", APP_VERSION_SIZE},
        {"version_block", APP_VERSION_BLOCK},
        {"version_query", APP_VERSION_QUERY},
        {"version_cut", APP_VERSION_CUT},
        {"version_errors", APP_VERSION_ERRORS},
        {"version_wide", APP_VERSION_WIDE},
        {"version_stack_balance", APP_VERSION_STACK_BALANCE},
    };

    run_volume_checks(context, version_checks, sizeof(version_checks) / sizeof(version_checks[0]),
                      2, false);
}

/* ADR-290: VerFindFileA's places over a disk with a running program, and the languages' names. */
static void run_version_find_suite(const SuiteContext *context)
{
    static const AppCheck version_checks[] = {
        {"version_find_places", APP_VERSION_FIND_PLACES},
        {"version_find_small", APP_VERSION_FIND_SMALL},
        {"version_find_in_use", APP_VERSION_FIND_IN_USE},
        {"version_find_names", APP_VERSION_FIND_NAMES},
        {"version_find_install", APP_VERSION_FIND_INSTALL},
    };

    run_volume_checks(context, version_checks, sizeof(version_checks) / sizeof(version_checks[0]),
                      2, false);
}

/* ADR-290: Windows 95's own files read as W2 read them (local). */
static void run_version_w95_suite(const SuiteContext *context)
{
    static const AppCheck version_checks[] = {
        {"version_w95_sizes", APP_VERSION_W95_SIZES},
        {"version_w95_heads", APP_VERSION_W95_HEADS},
        {"version_w95_places", APP_VERSION_W95_PLACES},
    };

    run_volume_checks(context, version_checks, sizeof(version_checks) / sizeof(version_checks[0]),
                      2, false);
}

/* ADR-251: the printer-installing calls our WINSPOOL.DRV does not build, each a stub. */
static void run_winspool_stubs_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"stubs_failed", APP_WINSPOOL_STUBS_FAILED},
        {"stubs_unwritten", APP_WINSPOOL_STUBS_UNWRITTEN},
        {"stubs_stack_balance", APP_WINSPOOL_STUBS_STACK_BALANCE},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* ADR-855: our DLLs for what is not installed here. */
static void run_not_installed_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"not_installed_input_method", APP_NOT_INSTALLED_INPUT_METHOD},
        {"not_installed_video", APP_NOT_INSTALLED_VIDEO},
        {"not_installed_network_play", APP_NOT_INSTALLED_NETWORK_PLAY},
        {"not_installed_direct_input", APP_NOT_INSTALLED_DIRECT_INPUT},
        {"not_installed_stack_balance", APP_NOT_INSTALLED_STACK_BALANCE},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* ADR-247: RtlUnwind, as a compiler's __except calls it and called directly. */
static void run_seh_unwind_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"order", APP_SEHU_ORDER},
        {"record", APP_SEHU_RECORD},
        {"return", APP_SEHU_RETURN},
        {"exit_unwind", APP_SEHU_EXIT},
        {"noncontinuable", APP_SEHU_NONCONTINUABLE},
        {"disposition", APP_SEHU_DISPOSITION},
        {"collided", APP_SEHU_COLLIDED},
        {"target", APP_SEHU_TARGET},
        {"chain_kept", APP_SEHU_CHAIN_KEPT},
        {"stack_balance", APP_SEHU_STACK_BALANCE},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/*
 * The gate's descriptor, read back from the table the CPU is using. Nothing a
 * program at ring 0 does can tell a DPL 3 gate from a DPL 0 one, so this is
 * the only place the difference shows before TG14.
 */
static uint32_t gate_privilege(uint32_t vector)
{
    struct __attribute__((packed))
    {
        uint16_t limit;
        uint32_t base;
    } idtr;

    __asm__ __volatile__("sidt %0" : "=m"(idtr));

    const uint8_t *gate = (const uint8_t *) (uintptr_t) (idtr.base + vector * 8);

    return (gate[5] >> 5) & 3U;
}

static bool is_only_syscall_gate_open(void)
{
    for (uint32_t vector = 0; vector < IDT_CPU_EXCEPTION_VECTORS; vector++) {
        if (gate_privilege(vector) != 0) {
            return false;
        }
    }

    for (uint32_t line = 0; line < PIC_VECTORS_LEN; line++) {
        if (gate_privilege(PIC_VECTOR_BASE + line) != 0) {
            return false;
        }
    }

    return gate_privilege(IDT_SYSCALL_VECTOR) == 3;
}

/*
 * TG13: the program reaches KERNEL32 only through the thunks it finds in the
 * image at 0xBFF70000, and judges what came back itself. The kernel can add
 * only that the gate really served those calls.
 */
static void run_syscall_checks(const SuiteContext *context)
{
    static const AppCheck syscall_checks[] = {
        {"k32_image_found", APP_SYSCALL_IMAGE},
        {"syscall_result", APP_SYSCALL_RESULT},
        {"syscall_preserves", APP_SYSCALL_PRESERVED},
        {"syscall_write", APP_SYSCALL_WRITE},
        {"syscall_last_error", APP_SYSCALL_LAST_ERROR},
        {"set_last_error", APP_SYSCALL_SET_LAST_ERROR},
        {"yield_alone", APP_SYSCALL_YIELD_ALONE},
        {"stack_balance", APP_SYSCALL_STACK_BALANCE},
    };

    qemu_test_check("syscall_gate_dpl", is_only_syscall_gate_open());

    uint32_t before = syscall_dispatch_count();

    run_self_checking_application(context, syscall_checks,
                                  sizeof(syscall_checks) / sizeof(syscall_checks[0]));

    /* GetStdHandle and WriteFile twice each, and ExitProcess. */
    qemu_test_check("syscalls_dispatched", syscall_dispatch_count() - before >= 5);
}

/*
 * TG14: only the program can see its own selectors and flags, so it reports
 * them; the kernel adds only the checks every run makes.
 */
static void run_ring3_checks(const SuiteContext *context)
{
    static const AppCheck ring3_checks[] = {
        {"ring3_code", APP_RING3_CODE},
        {"ring3_stack", APP_RING3_STACK},
        {"ring3_data", APP_RING3_DATA},
        {"ring3_flags", APP_RING3_FLAGS},
        {"ring3_seh_head", APP_RING3_SEH_HEAD},
        {"ring3_stack_bounds", APP_RING3_STACK_BOUNDS},
        {"ring3_last_error", APP_RING3_LAST_ERROR},
        {"ring3_kernel32_readable", APP_RING3_KERNEL32_READABLE},
    };

    run_self_checking_application(context, ring3_checks,
                                  sizeof(ring3_checks) / sizeof(ring3_checks[0]));
}

static void run_environment_checks(const SuiteContext *context)
{
    static const AppCheck environment_checks[] = {
        {"env_pristine", APP_ENV_PRISTINE},
        {"env_found", APP_ENV_FOUND},
        {"env_any_case", APP_ENV_ANY_CASE},
        {"env_too_small", APP_ENV_TOO_SMALL},
        {"env_size_query", APP_ENV_SIZE_QUERY},
        {"env_missing", APP_ENV_MISSING},
        {"env_whole_name", APP_ENV_WHOLE_NAME},
        {"env_bad_pointers", APP_ENV_BAD_POINTERS},
        {"env_freed", APP_ENV_FREED},
        {"env_in_place", APP_ENV_IN_PLACE},
        {"env_stack_balance", APP_ENV_STACK_BALANCE},
        {"env_set", APP_ENV_SET},
        {"env_delete", APP_ENV_DELETE},
        {"env_set_refusals", APP_ENV_SET_REFUSALS},
    };

    run_self_checking_application(context, environment_checks,
                                  sizeof(environment_checks) / sizeof(environment_checks[0]));
}

static void run_localtime_checks(const SuiteContext *context)
{
    static const AppCheck localtime_checks[] = {
        {"localtime_date", APP_LOCALTIME_DATE},
        {"localtime_weekday", APP_LOCALTIME_WEEKDAY},
        {"localtime_time", APP_LOCALTIME_TIME},
        {"localtime_milliseconds", APP_LOCALTIME_MILLISECONDS},
        {"localtime_steady", APP_LOCALTIME_STEADY},
        {"localtime_exact_size", APP_LOCALTIME_EXACT_SIZE},
        {"localtime_last_error", APP_LOCALTIME_LAST_ERROR},
        {"localtime_stack_balance", APP_LOCALTIME_STACK_BALANCE},
    };

    run_self_checking_application(context, localtime_checks,
                                  sizeof(localtime_checks) / sizeof(localtime_checks[0]));
}

static void run_locale_checks(const SuiteContext *context)
{
    static const AppCheck locale_checks[] = {
        {"locale_info", APP_LOCALE_INFO},
        {"locale_info_sizes", APP_LOCALE_INFO_SIZES},
        {"locale_info_refusals", APP_LOCALE_INFO_REFUSALS},
        {"locale_dates", APP_LOCALE_DATES},
        {"locale_date_refusals", APP_LOCALE_DATE_REFUSALS},
        {"locale_times", APP_LOCALE_TIMES},
        {"locale_time_now", APP_LOCALE_TIME_NOW},
        {"locale_last_error", APP_LOCALE_LAST_ERROR},
        {"locale_stack_balance", APP_LOCALE_STACK_BALANCE},
    };

    run_self_checking_application(context, locale_checks,
                                  sizeof(locale_checks) / sizeof(locale_checks[0]));
}

static void run_files_checks(const SuiteContext *context)
{
    static const AppCheck files_checks[] = {
        {"files_open", APP_FILES_OPEN},
        {"files_create", APP_FILES_CREATE},
        {"files_names", APP_FILES_NAMES},
        {"files_handles", APP_FILES_HANDLES},
        {"files_stack_balance", APP_FILES_STACK_BALANCE},
    };

    run_self_checking_application(context, files_checks,
                                  sizeof(files_checks) / sizeof(files_checks[0]));
}

/* Nothing serves a component's faults, so its stack is there whole from the start (ADR-801). */
static bool component_stacks_whole(void)
{
    bool whole = true;

    for (Component *component = component_next(NULL); component != NULL;
         component = component_next(component)) {
        const Thread *thread = component->process != NULL && process_running(component->process)
                                   ? process_primary_thread(component->process)
                                   : NULL;

        whole = whole && (thread == NULL || thread->stack_low == thread->stack_base);
    }

    return whole;
}

/*
 * A drive a file system's server offers (ADR-178): the boot's list is
 * started, its last component offers C:, and the program asks of it.
 * Afterwards the volume is there while its server lives, and gone once it
 * ends, its region given back with it. The servers started before the
 * program, so space_destroyed holds the run to the memory there was before
 * either. The list may hold more than the drive's @p components: a sound
 * card's drivers (ADR-369, ADR-370).
 */
static void run_drive_checks(const SuiteContext *context, const AppCheck *checks, size_t checks_len,
                             uint32_t components, uint32_t drives, bool server_ends,
                             bool program_is_init)
{
    PhysSnapshot before = phys_snapshot(context->allocator);
    ComponentBootReport report;
    component_boot_result_t started = suite_start_components(context, &report);

    qemu_test_check("volume_offered", started == ComponentBootStarted &&
                                          report.ready_len >= components && volume_ready('C') &&
                                          volume_ready('D') == (drives == 2) &&
                                          volumes_live() == drives);

    if (program_is_init) {
        run_init_checking_application(context, checks, checks_len);
    } else {
        run_self_checking_application(context, checks, checks_len);
    }

    qemu_test_check("component_stacks", component_stacks_whole());
    qemu_test_check("volume_after_run", server_ends
                                            ? volumes_live() == 0
                                            : volumes_live() == drives && volume_ready('c'));
    qemu_test_check("files_closed", file_objects_live() == 0);

    space_baseline = before;
    end_others(process_current());

    qemu_test_check("volumes_released",
                    volumes_live() == 0 && components_live() == 0 && component_regions_live() == 0);
}

static void run_volume_checks_as(const SuiteContext *context, const AppCheck *checks,
                                 size_t checks_len, uint32_t components, bool server_ends,
                                 bool program_is_init)
{
    run_drive_checks(context, checks, checks_len, components, 1, server_ends, program_is_init);
}

static void run_volume_checks(const SuiteContext *context, const AppCheck *checks,
                              size_t checks_len, uint32_t components, bool server_ends)
{
    run_volume_checks_as(context, checks, checks_len, components, server_ends, false);
}

/*
 * The toy server answers attributes and nothing else, mounting nothing: the
 * kernel is told not to ask it to mount what it offers (ADR-183).
 */
static void run_volume_suite(const SuiteContext *context)
{
    static const AppCheck volume_checks[] = {
        {"volume_known", APP_VOLUME_KNOWN},
        {"volume_spellings", APP_VOLUME_SPELLINGS},
        {"volume_other_drive", APP_VOLUME_OTHER_DRIVE},
        {"volume_stack_balance", APP_VOLUME_STACK_BALANCE},
        {"volume_made", APP_VOLUME_MADE},
    };

    volume_set_automount(false);
    run_volume_checks(context, volume_checks, sizeof(volume_checks) / sizeof(volume_checks[0]), 1,
                      false);
}

static void run_volume_dies_suite(const SuiteContext *context)
{
    static const AppCheck volume_checks[] = {
        {"volume_dies", APP_VOLUME_DIES},
        {"volume_stack_balance", APP_VOLUME_STACK_BALANCE},
    };

    volume_set_automount(false);
    run_volume_checks(context, volume_checks, sizeof(volume_checks) / sizeof(volume_checks[0]), 1,
                      true);
}

static void run_volume_full_suite(const SuiteContext *context)
{
    static const AppCheck volume_checks[] = {
        {"volume_full", APP_VOLUME_FULL},
        {"volume_stack_balance", APP_VOLUME_STACK_BALANCE},
    };

    volume_set_automount(false);
    run_volume_checks(context, volume_checks, sizeof(volume_checks) / sizeof(volume_checks[0]), 1,
                      false);
}

/*
 * The restart test's list (components/tests/restart.system), its toy server
 * mounting nothing: the program, named init, starts its components again
 * (ADR-184), and afterwards the server it started last offers C:.
 */
static void run_component_restart_suite(const SuiteContext *context)
{
    static const AppCheck restart_checks[] = {
        {"restart_alive", APP_RESTART_ALIVE},
        {"restart_client", APP_RESTART_CLIENT},
        {"restart_ended", APP_RESTART_ENDED},
        {"restart_server", APP_RESTART_SERVER},
        {"restart_unknown", APP_RESTART_UNKNOWN},
        {"restart_stack_balance", APP_RESTART_STACK_BALANCE},
        {"restart_told", APP_RESTART_TOLD},
        {"restart_unready", APP_RESTART_UNREADY},
    };

    volume_set_automount(false);
    run_volume_checks_as(context, restart_checks,
                         sizeof(restart_checks) / sizeof(restart_checks[0]), 2, false, true);
}

/*
 * The wave test's list (components/tests/wave.system): the Sound Blaster 16's
 * driver and the audio server, which offers the kernel its sound device
 * (ADR-386). The program plays its tune through 0xF041 and leaves the device
 * free; once the components end, the device goes, and their regions with it.
 */
/* Two components play sound; four carry C: too, which must be offered as well. */
/* A program named init over the card's driver, the network process and a client (ADR-699). */
static void run_component_net_restart_suite(const SuiteContext *context)
{
    static const AppCheck restart_checks[] = {
        {"net_restart_client", APP_NET_RESTART_CLIENT},
        {"net_restart_driver", APP_NET_RESTART_DRIVER},
        {"net_restart_stack", APP_NET_RESTART_STACK},
    };
    PhysSnapshot before = phys_snapshot(context->allocator);
    ComponentBootReport report;
    component_boot_result_t started = suite_start_components(context, &report);

    qemu_test_check("net_offered", started == ComponentBootStarted && report.ready_len == 3);
    run_init_checking_application(context, restart_checks,
                                  sizeof(restart_checks) / sizeof(restart_checks[0]));

    space_baseline = before;
    end_others(process_current());

    qemu_test_check("net_released", components_live() == 0 && component_regions_live() == 0);
}

/*
 * A program over the network process, or a toy one (ADR-702): the kernel has
 * its offer before the program starts, and after it no room of its region is
 * taken any more, and no socket is left.
 */
static void run_network_checks_as(const SuiteContext *context, const AppCheck *checks,
                                  size_t checks_len, bool server_ends, bool program_is_init)
{
    PhysSnapshot before = phys_snapshot(context->allocator);
    ComponentBootReport report;
    component_boot_result_t started = suite_start_components(context, &report);

    qemu_test_check("network_offered", started == ComponentBootStarted && report.ready_len == 1 &&
                                           net_client_offered());
    if (program_is_init) {
        run_init_checking_application(context, checks, checks_len);
    } else {
        run_self_checking_application(context, checks, checks_len);
    }
    qemu_test_check("network_after_run", net_client_offered() == !server_ends &&
                                             net_client_rooms_taken() == 0 && sockets_live() == 0 &&
                                             socket_pending_live() == 0);

    space_baseline = before;
    end_others(process_current());

    qemu_test_check("network_released", !net_client_offered() && components_live() == 0 &&
                                            component_regions_live() == 0);
}

static void run_network_checks(const SuiteContext *context, const AppCheck *checks,
                               size_t checks_len, bool server_ends)
{
    run_network_checks_as(context, checks, checks_len, server_ends, false);
}

static void run_winsock_link_suite(const SuiteContext *context)
{
    static const AppCheck link_checks[] = {
        {"link_status", APP_NET_LINK_STATUS},
        {"link_configure", APP_NET_LINK_CONFIGURE},
        {"link_refused", APP_NET_LINK_REFUSED},
        {"link_pointers", APP_NET_LINK_POINTERS},
        {"link_stack_balance", APP_NET_LINK_STACK_BALANCE},
    };

    run_network_checks(context, link_checks, sizeof(link_checks) / sizeof(link_checks[0]), false);
}

static void run_winsock_link_toy_suite(const SuiteContext *context)
{
    static const AppCheck toy_checks[] = {
        {"link_bytes", APP_NET_LINK_BYTES},
        {"link_lies", APP_NET_LINK_LIES},
        {"link_ended", APP_NET_LINK_ENDED},
        {"link_full", APP_NET_LINK_FULL},
        {"link_turns", APP_NET_LINK_TURNS},
        {"link_stack_balance", APP_NET_LINK_STACK_BALANCE},
        {"link_unwritable", APP_NET_LINK_UNWRITABLE},
    };

    run_network_checks(context, toy_checks, sizeof(toy_checks) / sizeof(toy_checks[0]), false);
}

static void run_winsock_link_dies_suite(const SuiteContext *context)
{
    static const AppCheck dies_checks[] = {
        {"link_dies", APP_NET_LINK_DIES},
        {"link_stack_balance", APP_NET_LINK_STACK_BALANCE},
    };

    run_network_checks(context, dies_checks, sizeof(dies_checks) / sizeof(dies_checks[0]), true);
}

static void run_winsock_sockets_suite(const SuiteContext *context)
{
    static const AppCheck sockets_checks[] = {
        {"sockets_made", APP_SOCKETS_MADE},
        {"sockets_not_one", APP_SOCKETS_NOT_ONE},
        {"sockets_talk", APP_SOCKETS_TALK},
        {"sockets_refused", APP_SOCKETS_REFUSED},
        {"sockets_kernel", APP_SOCKETS_KERNEL},
        {"sockets_copies", APP_SOCKETS_COPIES},
        {"sockets_child", APP_SOCKETS_CHILD},
        {"sockets_many", APP_SOCKETS_MANY},
        {"sockets_names", APP_SOCKETS_NAMES},
        {"sockets_left", APP_SOCKETS_LEFT},
        {"sockets_stack_balance", APP_SOCKETS_STACK_BALANCE},
    };

    run_network_checks(context, sockets_checks, sizeof(sockets_checks) / sizeof(sockets_checks[0]),
                       false);
}

static void run_winsock_sockets_toy_suite(const SuiteContext *context)
{
    static const AppCheck toy_checks[] = {
        {"sockets_left_asking", APP_SOCKETS_LEFT_ASKING},
        {"sockets_no_room", APP_SOCKETS_NO_ROOM},
        {"sockets_not_one", APP_SOCKETS_NOT_ONE},
        {"sockets_stack_balance", APP_SOCKETS_STACK_BALANCE},
    };

    run_network_checks(context, toy_checks, sizeof(toy_checks) / sizeof(toy_checks[0]), false);
}

static void run_winsock_sockets_dies_suite(const SuiteContext *context)
{
    static const AppCheck dies_checks[] = {
        {"sockets_dies", APP_SOCKETS_DIES},
        {"sockets_stack_balance", APP_SOCKETS_STACK_BALANCE},
    };

    run_network_checks(context, dies_checks, sizeof(dies_checks) / sizeof(dies_checks[0]), true);
}

static void run_winsock_sockets_restart_suite(const SuiteContext *context)
{
    static const AppCheck restart_checks[] = {
        {"sockets_restart", APP_SOCKETS_RESTART},
        {"sockets_stack_balance", APP_SOCKETS_STACK_BALANCE},
    };

    run_network_checks_as(context, restart_checks,
                          sizeof(restart_checks) / sizeof(restart_checks[0]), false, true);
}

static void run_winsock_wait_suite(const SuiteContext *context)
{
    static const AppCheck wait_checks[] = {
        {"wait_one", APP_NET_WAIT_ONE},
        {"wait_time", APP_NET_WAIT_TIME},
        {"wait_many", APP_NET_WAIT_MANY},
        {"wait_closed", APP_NET_WAIT_CLOSED},
        {"wait_together", APP_NET_WAIT_TOGETHER},
        {"wait_in_turn", APP_NET_WAIT_IN_TURN},
        {"wait_ended", APP_NET_WAIT_ENDED},
        {"wait_network", APP_NET_WAIT_NETWORK},
        {"wait_refused", APP_NET_WAIT_REFUSED},
        {"wait_stack_balance", APP_NET_WAIT_STACK_BALANCE},
    };

    run_network_checks(context, wait_checks, sizeof(wait_checks) / sizeof(wait_checks[0]), false);
}

static void run_winsock_files_suite(const SuiteContext *context)
{
    static const AppCheck files_checks[] = {
        {"files_pass", APP_NET_FILES_PASS},
        {"files_waits", APP_NET_FILES_WAITS},
        {"files_much", APP_NET_FILES_MUCH},
        {"files_ends", APP_NET_FILES_ENDS},
        {"files_refused", APP_NET_FILES_REFUSED},
        {"files_closed", APP_NET_FILES_CLOSED},
        {"files_no_file", APP_NET_FILES_NO_FILE},
        {"files_overlapped", APP_NET_FILES_OVERLAPPED},
        {"files_notes", APP_NET_FILES_NOTES},
        {"files_all_closed", APP_NET_FILES_ALL_CLOSED},
        {"files_program_ends", APP_NET_FILES_PROGRAM_ENDS},
        {"files_stack_balance", APP_NET_FILES_STACK_BALANCE},
    };

    run_network_checks(context, files_checks, sizeof(files_checks) / sizeof(files_checks[0]),
                       false);
}

static void run_winsock_loopback_suite(const SuiteContext *context)
{
    static const AppCheck loopback_checks[] = {
        {"loopback_stream", APP_LOOPBACK_STREAM},
        {"loopback_seen_at_once", APP_LOOPBACK_SEEN_AT_ONCE},
        {"loopback_much", APP_LOOPBACK_MUCH},
        {"loopback_datagrams", APP_LOOPBACK_DATAGRAMS},
        {"loopback_no_waiting", APP_LOOPBACK_NO_WAITING},
        {"loopback_select_times", APP_LOOPBACK_SELECT_TIMES},
        {"loopback_time_limit", APP_LOOPBACK_TIME_LIMIT},
        {"loopback_callers", APP_LOOPBACK_CALLERS},
        {"loopback_hook", APP_LOOPBACK_HOOK},
        {"loopback_odd", APP_LOOPBACK_ODD},
        {"loopback_many", APP_LOOPBACK_MANY},
        {"loopback_refused", APP_LOOPBACK_REFUSED},
        {"loopback_names", APP_LOOPBACK_NAMES},
        {"loopback_outside", APP_LOOPBACK_OUTSIDE},
        {"loopback_cleanup", APP_LOOPBACK_CLEANUP},
        {"loopback_stack_balance", APP_LOOPBACK_STACK_BALANCE},
    };

    run_network_checks(context, loopback_checks,
                       sizeof(loopback_checks) / sizeof(loopback_checks[0]), false);
}

/* Threads that wait in WSOCK32.DLL's calls are ended, or their network is (ADR-704). */
static void run_winsock_ends_suite(const SuiteContext *context, bool network_ends)
{
    static const AppCheck ends_checks[] = {
        {"ends_waiting", APP_WINSOCK_ENDS_WAITING},
        {"ends_beside", APP_WINSOCK_ENDS_BESIDE},
        {"ends_goes_on", APP_WINSOCK_ENDS_GOES_ON},
        {"ends_stack_balance", APP_WINSOCK_ENDS_STACK_BALANCE},
    };

    run_network_checks_as(context, ends_checks, sizeof(ends_checks) / sizeof(ends_checks[0]), false,
                          network_ends);
}

#ifdef CONFIG_GUI
/* What windows are told of sockets, beside what Windows 95's traces hold (ADR-708). */
static void run_gui_socket_messages_suite(const SuiteContext *context)
{
    static const AppCheck messages_checks[] = {
        {"messages_datagrams", APP_SOCKET_MESSAGES_DATAGRAMS},
        {"messages_full", APP_SOCKET_MESSAGES_FULL},
        {"messages_callers", APP_SOCKET_MESSAGES_CALLERS},
        {"messages_handles", APP_SOCKET_MESSAGES_HANDLES},
        {"messages_program_ends", APP_SOCKET_MESSAGES_PROGRAM_ENDS},
        {"messages_shut", APP_SOCKET_MESSAGES_SHUT},
        {"messages_cut", APP_SOCKET_MESSAGES_CUT},
        {"messages_again", APP_SOCKET_MESSAGES_AGAIN},
        {"messages_urgent", APP_SOCKET_MESSAGES_URGENT},
        {"messages_behind", APP_SOCKET_MESSAGES_BEHIND},
        {"messages_network_ends", APP_SOCKET_MESSAGES_NETWORK_ENDS},
        {"messages_stack_balance", APP_SOCKET_MESSAGES_STACK_BALANCE},
    };

    run_network_checks_as(context, messages_checks,
                          sizeof(messages_checks) / sizeof(messages_checks[0]), false, true);
}

/* Names asked for with a message, beside what Windows 95's trace holds (ADR-713). */
static void run_gui_name_messages_suite(const SuiteContext *context)
{
    static const AppCheck names_checks[] = {
        {"names_service", APP_NAME_MESSAGES_SERVICE},
        {"names_many", APP_NAME_MESSAGES_MANY},
        {"names_full", APP_NAME_MESSAGES_FULL},
        {"names_unheard", APP_NAME_MESSAGES_UNHEARD},
        {"names_too_many", APP_NAME_MESSAGES_TOO_MANY},
        {"names_cleanup", APP_NAME_MESSAGES_CLEANUP},
        {"names_library", APP_NAME_MESSAGES_LIBRARY},
        {"names_stack_balance", APP_NAME_MESSAGES_STACK_BALANCE},
    };

    /* The drive's two, for the files SERVICES and PROTOCOL, the card's driver and the network. */
    run_volume_checks(context, names_checks, sizeof(names_checks) / sizeof(names_checks[0]), 4,
                      false);
}
#endif

static void run_winsock_wait_restart_suite(const SuiteContext *context)
{
    static const AppCheck restart_checks[] = {
        {"wait_restart", APP_NET_WAIT_RESTART},
        {"wait_stack_balance", APP_NET_WAIT_STACK_BALANCE},
    };

    run_network_checks_as(context, restart_checks,
                          sizeof(restart_checks) / sizeof(restart_checks[0]), false, true);
}

static void run_winsock_link_none_suite(const SuiteContext *context)
{
    static const AppCheck none_checks[] = {
        {"link_none", APP_NET_LINK_NONE},
        {"link_stack_balance", APP_NET_LINK_STACK_BALANCE},
    };

    run_self_checking_application(context, none_checks,
                                  sizeof(none_checks) / sizeof(none_checks[0]));
}

static void run_wave_checks(const SuiteContext *context, const AppCheck *checks, size_t checks_len,
                            uint32_t components)
{
    PhysSnapshot before = phys_snapshot(context->allocator);
    ComponentBootReport report;
    component_boot_result_t started = suite_start_components(context, &report);

    qemu_test_check("wave_offered", started == ComponentBootStarted &&
                                        report.ready_len == components && wave_ready() &&
                                        (components == 2 || volume_ready('C')));
    run_self_checking_application(context, checks, checks_len);
    qemu_test_check("wave_after_run", wave_ready() && !wave_held());

    space_baseline = before;
    end_others(process_current());

    qemu_test_check("wave_released", !wave_live() && volumes_live() == 0 &&
                                         components_live() == 0 && component_regions_live() == 0);
}

static void run_component_wave_suite(const SuiteContext *context)
{
    static const AppCheck wave_checks[] = {
        {"wave_devices", APP_WAVE_DEVICES},
        {"wave_not_open", APP_WAVE_NOT_OPEN},
        {"wave_bad_format", APP_WAVE_BAD_FORMAT},
        {"wave_opened", APP_WAVE_OPENED},
        {"wave_busy", APP_WAVE_BUSY},
        {"wave_finished", APP_WAVE_FINISHED},
        {"wave_closed", APP_WAVE_CLOSED},
        {"wave_stack_balance", APP_WAVE_STACK_BALANCE},
        {"wave_large", APP_WAVE_LARGE},
        {"wave_room", APP_WAVE_ROOM},
    };

    run_wave_checks(context, wave_checks, sizeof(wave_checks) / sizeof(wave_checks[0]), 2);
}

/*
 * The FM chip's driver alone (ADR-729): it offers the kernel the chip, or
 * finds none and leaves, and the boot goes on either way. The program leaves
 * the chip free; once the driver ends, the chip goes, and its region with it.
 */
static void run_fm_checks(const SuiteContext *context, const AppCheck *checks, size_t checks_len,
                          bool chip, bool program_is_init)
{
    PhysSnapshot before = phys_snapshot(context->allocator);
    ComponentBootReport report;
    component_boot_result_t started = suite_start_components(context, &report);

    qemu_test_check("fm_offered", started == ComponentBootStarted && fm_ready() == chip);
    if (program_is_init) {
        run_init_checking_application(context, checks, checks_len);
    } else {
        run_self_checking_application(context, checks, checks_len);
    }
    qemu_test_check("fm_after_run", fm_ready() == chip && !fm_held());

    space_baseline = before;
    end_others(process_current());

    qemu_test_check("fm_released",
                    !fm_ready() && components_live() == 0 && component_regions_live() == 0);
}

static void run_component_fm_suite(const SuiteContext *context)
{
    static const AppCheck fm_checks[] = {
        {"fm_voices", APP_FM_VOICES},
        {"fm_not_open", APP_FM_NOT_OPEN},
        {"fm_busy", APP_FM_BUSY},
        {"fm_full", APP_FM_FULL},
        {"fm_bad_pointer", APP_FM_BAD_POINTER},
        {"fm_bad_call", APP_FM_BAD_CALL},
        {"fm_played", APP_FM_PLAYED},
        {"fm_closed", APP_FM_CLOSED},
        {"fm_child", APP_FM_CHILD},
        {"fm_again", APP_FM_AGAIN},
        {"fm_stack_balance", APP_FM_STACK_BALANCE},
    };

    run_fm_checks(context, fm_checks, sizeof(fm_checks) / sizeof(fm_checks[0]), true, false);
}

static void run_component_fm_none_suite(const SuiteContext *context)
{
    static const AppCheck none_checks[] = {
        {"fm_none", APP_FM_NONE},
        {"fm_stack_balance", APP_FM_STACK_BALANCE},
    };

    run_fm_checks(context, none_checks, sizeof(none_checks) / sizeof(none_checks[0]), false, false);
}

static void run_component_fm_restart_suite(const SuiteContext *context)
{
    static const AppCheck restart_checks[] = {
        {"fm_restarted", APP_FM_RESTARTED},
        {"fm_lost", APP_FM_LOST},
        {"fm_played", APP_FM_PLAYED},
        {"fm_stack_balance", APP_FM_STACK_BALANCE},
    };

    run_fm_checks(context, restart_checks, sizeof(restart_checks) / sizeof(restart_checks[0]), true,
                  true);
}

/* DirectSound's buffers over the same list (ADR-492); every one freed with its program. */
static void run_dsound_buffers_suite(const SuiteContext *context)
{
    static const AppCheck buffers_checks[] = {
        {"dsound_buffers_made", APP_SOUND_BUFFERS_MADE},
        {"dsound_buffers_set", APP_SOUND_BUFFERS_SET},
        {"dsound_buffers_refused", APP_SOUND_BUFFERS_REFUSED},
        {"dsound_buffers_many", APP_SOUND_BUFFERS_MANY},
        {"dsound_buffers_given_back", APP_SOUND_BUFFERS_GIVEN_BACK},
        {"dsound_buffers_orphans", APP_SOUND_BUFFERS_ORPHANS},
    };

    run_wave_checks(context, buffers_checks, sizeof(buffers_checks) / sizeof(buffers_checks[0]), 2);
    qemu_test_check("dsound_buffers_freed", sound_buffers_live() == 0);
}

/* DirectSound's buffers mixed by the audio server (ADR-493): the arpeggio played from one. */
static void run_dsound_mix_suite(const SuiteContext *context)
{
    static const AppCheck mix_checks[] = {
        {"dsound_mix_made", APP_SOUND_MIX_MADE},
        {"dsound_mix_moved", APP_SOUND_MIX_MOVED},
        {"dsound_mix_ended", APP_SOUND_MIX_ENDED},
        {"dsound_mix_wrapped", APP_SOUND_MIX_WRAPPED},
        {"dsound_mix_stopped", APP_SOUND_MIX_STOPPED},
    };

    run_wave_checks(context, mix_checks, sizeof(mix_checks) / sizeof(mix_checks[0]), 2);
    qemu_test_check("dsound_buffers_freed", sound_buffers_live() == 0);
}

/* With no sound card there is no buffer to make. */
static void run_dsound_buffers_none_suite(const SuiteContext *context)
{
    static const AppCheck none_checks[] = {
        {"dsound_buffers_no_device", APP_SOUND_BUFFERS_NO_DEVICE},
    };

    run_self_checking_application(context, none_checks,
                                  sizeof(none_checks) / sizeof(none_checks[0]));
}

#ifdef CONFIG_GUI
/* WINMM's waveOut over the same list (ADR-387): the tune played as Windows programs play. */
static void run_winmm_waveout_suite(const SuiteContext *context)
{
    static const AppCheck winmm_checks[] = {
        {"winmm_devices", APP_WINMM_DEVICES},
        {"winmm_query", APP_WINMM_QUERY},
        {"winmm_text", APP_WINMM_TEXT},
        {"winmm_open", APP_WINMM_OPEN},
        {"winmm_allocated", APP_WINMM_ALLOCATED},
        {"winmm_done", APP_WINMM_DONE},
        {"winmm_position", APP_WINMM_POSITION},
        {"winmm_unprepared", APP_WINMM_UNPREPARED},
        {"winmm_still_playing", APP_WINMM_STILL_PLAYING},
        {"winmm_closed", APP_WINMM_CLOSED},
        {"winmm_paused_write", APP_WINMM_PAUSED_WRITE},
        {"winmm_reset_unwritten", APP_WINMM_RESET_UNWRITTEN},
        {"winmm_stack_balance", APP_WINMM_STACK_BALANCE},
    };

    run_wave_checks(context, winmm_checks, sizeof(winmm_checks) / sizeof(winmm_checks[0]), 2);
}

/* WINMM's PlaySound over C: and the wave device (ADR-388): events, files, memory, resources. */
static void run_winmm_playsound_suite(const SuiteContext *context)
{
    static const AppCheck playsound_checks[] = {
        {"playsound_alias", APP_PLAYSOUND_ALIAS},
        {"playsound_missing", APP_PLAYSOUND_MISSING},
        {"playsound_no_file", APP_PLAYSOUND_NO_FILE},
        {"playsound_file", APP_PLAYSOUND_FILE},
        {"playsound_memory", APP_PLAYSOUND_MEMORY},
        {"playsound_resource", APP_PLAYSOUND_RESOURCE},
        {"playsound_async", APP_PLAYSOUND_ASYNC},
        {"playsound_loop", APP_PLAYSOUND_LOOP},
        {"playsound_alias_id", APP_PLAYSOUND_ALIAS_ID},
        {"playsound_default", APP_PLAYSOUND_DEFAULT},
        {"playsound_mmio", APP_PLAYSOUND_MMIO},
        {"playsound_mmio_seek", APP_PLAYSOUND_MMIO_SEEK},
        {"playsound_mmio_in_place", APP_PLAYSOUND_MMIO_IN_PLACE},
        {"playsound_mmio_set_buffer", APP_PLAYSOUND_MMIO_SET_BUFFER},
        {"playsound_stack_balance", APP_PLAYSOUND_STACK_BALANCE},
    };

    run_wave_checks(context, playsound_checks,
                    sizeof(playsound_checks) / sizeof(playsound_checks[0]), 4);
}

/* MCI's sequencer over C: and the FM chip (ADR-731): a song's plays, notices and pauses. */
static void run_winmm_midi_suite(const SuiteContext *context)
{
    /* clang-format off */
    static const AppCheck midi_checks[] = {
        {"midi_opened", APP_MIDI_OPENED},
        {"midi_port", APP_MIDI_PORT},
        {"midi_whole", APP_MIDI_WHOLE},
        {"midi_at_its_end", APP_MIDI_AT_ITS_END},
        {"midi_part", APP_MIDI_PART},
        {"midi_paused", APP_MIDI_PAUSED},
        {"midi_stopped", APP_MIDI_STOPPED},
        {"midi_slower", APP_MIDI_SLOWER},
        {"midi_in_use", APP_MIDI_IN_USE},
        {"midi_superseded", APP_MIDI_SUPERSEDED},
        {"midi_closed", APP_MIDI_CLOSED},
        {"midi_stack_balance", APP_MIDI_STACK_BALANCE},
    };
    /* clang-format on */

    run_fm_checks(context, midi_checks, sizeof(midi_checks) / sizeof(midi_checks[0]), true, false);
}

/* WINMM's time calls (ADR-389): no card, no list, the program and WINMM alone. */
static void run_winmm_time_suite(const SuiteContext *context)
{
    static const AppCheck time_checks[] = {
        {"time_steps", APP_TIME_STEPS},
        {"time_caps", APP_TIME_CAPS},
        {"time_oneshot", APP_TIME_ONESHOT},
        {"time_periodic", APP_TIME_PERIODIC},
        {"time_kill", APP_TIME_KILL},
        {"time_bad", APP_TIME_BAD},
        {"time_event", APP_TIME_EVENT},
        {"time_self_kill", APP_TIME_SELF_KILL},
        {"time_stack_balance", APP_TIME_STACK_BALANCE},
        {"time_system", APP_TIME_SYSTEM},
        {"time_kill_running", APP_TIME_KILL_RUNNING},
        {"time_one_thread", APP_TIME_ONE_THREAD},
        {"time_none_beside", APP_TIME_NONE_BESIDE},
        {"time_catch_up", APP_TIME_CATCH_UP},
        {"time_many", APP_TIME_MANY},
    };

    run_self_checking_application(context, time_checks,
                                  sizeof(time_checks) / sizeof(time_checks[0]));
}

/*
 * The screen's modes and a change of mode, as run V1 measured them (ADR-405),
 * over the display driver the boot started first.
 */
static void run_display_modes_suite(const SuiteContext *context)
{
    /* One check a line, in the order the program makes them. */
    /* clang-format off */
    static const AppCheck modes_checks[] = {
        {"modes_list", APP_MODES_LIST},
        {"modes_refusals", APP_MODES_REFUSALS},
        {"modes_tested", APP_MODES_TESTED},
        {"modes_changed", APP_MODES_CHANGED},
        {"modes_metrics", APP_MODES_METRICS},
        {"modes_placed", APP_MODES_PLACED},
        {"modes_back", APP_MODES_BACK},
        {"modes_taskbar", APP_MODES_TASKBAR},
        {"modes_kept", APP_MODES_KEPT},
        {"modes_wallpaper", APP_MODES_WALLPAPER},
        {"modes_stack_balance", APP_MODES_STACK_BALANCE},
    };
    /* clang-format on */

    run_self_checking_application(context, modes_checks,
                                  sizeof(modes_checks) / sizeof(modes_checks[0]));
}

/* A change of the screen's size with another thread's windows on it (ADR-728). */
static void run_display_owners_suite(const SuiteContext *context)
{
    static const AppCheck owners_checks[] = {
        {"owners_left", APP_OWNERS_LEFT},     {"owners_asked", APP_OWNERS_ASKED},
        {"owners_order", APP_OWNERS_ORDER},   {"owners_alone", APP_OWNERS_ALONE},
        {"owners_placed", APP_OWNERS_PLACED}, {"owners_woken", APP_OWNERS_WOKEN},
        {"owners_back", APP_OWNERS_BACK},     {"owners_fullscreen", APP_OWNERS_FULLSCREEN},
        {"owners_shown", APP_OWNERS_SHOWN},   {"owners_forgotten", APP_OWNERS_FORGOTTEN},
        {"owners_ended", APP_OWNERS_ENDED},   {"owners_told", APP_OWNERS_TOLD},
    };

    run_self_checking_application(context, owners_checks,
                                  sizeof(owners_checks) / sizeof(owners_checks[0]));
}

/* Another thread's windows maximized, restored, cascaded and tiled (ADR-728). */
static void run_arrange_owners_suite(const SuiteContext *context)
{
    static const AppCheck handed_checks[] = {
        {"handed_maximized", APP_HANDED_MAXIMIZED}, {"handed_opened", APP_HANDED_OPENED},
        {"handed_taken", APP_HANDED_TAKEN},         {"handed_own", APP_HANDED_OWN},
        {"handed_left", APP_HANDED_LEFT},           {"handed_cascade", APP_HANDED_CASCADE},
        {"handed_kept_out", APP_HANDED_KEPT_OUT},   {"handed_tile", APP_HANDED_TILE},
        {"handed_within", APP_HANDED_WITHIN},       {"handed_no_activate", APP_HANDED_NO_ACTIVATE},
        {"handed_drawn", APP_HANDED_DRAWN},         {"handed_ended", APP_HANDED_ENDED},
    };

    run_self_checking_application(context, handed_checks,
                                  sizeof(handed_checks) / sizeof(handed_checks[0]));
}

/* The windows a window owns, hidden and shown with it by its own thread and by another. */
static void run_owned_popups_suite(const SuiteContext *context)
{
    static const AppCheck owned_checks[] = {
        {"owned_closed", APP_OWNED_CLOSED},
        {"owned_opened", APP_OWNED_OPENED},
        {"owned_closed_from_here", APP_OWNED_CLOSED_FROM_HERE},
        {"owned_opened_from_here", APP_OWNED_OPENED_FROM_HERE},
        {"owned_opened_again", APP_OWNED_OPENED_AGAIN},
        {"owned_closed_again", APP_OWNED_CLOSED_AGAIN},
        {"owned_asked_from_here", APP_OWNED_ASKED_FROM_HERE},
        {"owned_ended", APP_OWNED_ENDED},
    };

    run_self_checking_application(context, owned_checks,
                                  sizeof(owned_checks) / sizeof(owned_checks[0]));
}

/* Owner-drawn controls painted again in part: what their owner drew elsewhere stays. */
static void run_owner_corners_suite(const SuiteContext *context)
{
    static const AppCheck corners_checks[] = {
        {"corners_button", APP_CORNERS_BUTTON},
        {"corners_list", APP_CORNERS_LIST},
        {"corners_combo", APP_CORNERS_COMBO},
    };

    run_self_checking_application(context, corners_checks,
                                  sizeof(corners_checks) / sizeof(corners_checks[0]));
}

/* A hidden window moved, sized and shown by one SetWindowPos: what it is told. */
static void run_shown_placed_suite(const SuiteContext *context)
{
    static const AppCheck shown_checks[] = {
        {"shown_top", APP_SHOWN_TOP},         {"shown_child", APP_SHOWN_CHILD},
        {"shown_clipped", APP_SHOWN_CLIPPED}, {"shown_its_own", APP_SHOWN_ITS_OWN},
        {"shown_moved", APP_SHOWN_MOVED},     {"shown_in_place", APP_SHOWN_IN_PLACE},
        {"shown_on_top", APP_SHOWN_ON_TOP},   {"shown_active", APP_SHOWN_ACTIVE},
        {"shown_hidden", APP_SHOWN_HIDDEN},
    };

    run_self_checking_application(context, shown_checks,
                                  sizeof(shown_checks) / sizeof(shown_checks[0]));
}

/* A window destroyed between being placed and its turn: it is left out, the others are not. */
static void run_placed_gone_suite(const SuiteContext *context)
{
    static const AppCheck gone_checks[] = {
        {"placed_gone_others", APP_PLACED_GONE_OTHERS},
        {"placed_gone_clipped", APP_PLACED_GONE_CLIPPED},
        {"placed_gone_maximized", APP_PLACED_GONE_MAXIMIZED},
    };

    run_self_checking_application(context, gone_checks,
                                  sizeof(gone_checks) / sizeof(gone_checks[0]));
}

/* Buttons compared with pictures of what their styles make of them. */
static void run_button_looks_suite(const SuiteContext *context)
{
    static const AppCheck looks_checks[] = {
        {"looks_aligned", APP_LOOKS_ALIGNED},
        {"looks_in_lines", APP_LOOKS_IN_LINES},
        {"looks_cut", APP_LOOKS_CUT},
        {"looks_beside", APP_LOOKS_BESIDE},
        {"looks_mark_and_lines", APP_LOOKS_MARK_AND_LINES},
        {"looks_grouped", APP_LOOKS_GROUPED},
        {"looks_pictured", APP_LOOKS_PICTURED},
        {"looks_held_mark", APP_LOOKS_HELD_MARK},
        {"looks_held_default", APP_LOOKS_HELD_DEFAULT},
    };

    run_self_checking_application(context, looks_checks,
                                  sizeof(looks_checks) / sizeof(looks_checks[0]));
}

static void report_count(const char *name, uint64_t value)
{
    serial_write(name);
    serial_write_hex8((uint32_t) (value >> 32));
    serial_write_hex8((uint32_t) value);
}

/*
 * How long drawing takes, which the program says itself, a line for each kind,
 * and whether each kept to its limit, where it was asked to hold them; and,
 * over the display driver, what the program's drawing sent it: how many posts
 * of how many pixels in all, how many of the posts were small, and how long
 * their answers took, the sum and the longest, in the performance counter's
 * steps.
 */
static DisplayTraffic run_draw_speed_suite(const SuiteContext *context)
{
    static const AppCheck speed_checks[] = {
        {"draw_speed_ended", APP_DRAW_SPEED_ENDED},
        {"draw_speed_kept", APP_DRAW_SPEED_KEPT},
    };

    display_traffic_watch(scheduler_counts);
    run_self_checking_application(context, speed_checks,
                                  sizeof(speed_checks) / sizeof(speed_checks[0]));

    DisplayTraffic seen = display_traffic();

    display_traffic_watch(NULL);
    serial_write("DISPLAY_TRAFFIC: posts=");
    serial_write_dec(seen.posts);
    serial_write(" small=");
    serial_write_dec(seen.small_posts);
    report_count(" pixels=", seen.pixels);
    report_count(" waited=", seen.waited);
    report_count(" longest=", seen.longest);
    serial_putc('\n');

    return seen;
}

/* How many changes the program makes with "/slowly", app_draw_speed.c's SLOW_TIMES. */
#define DRAW_SENT_CHANGES 20U
/*
 * The steps of the clock, 838 instructions each on the guest's own time, in
 * which the driver has a whole 640x480 screen up: twice what it takes for the
 * slower of the two kinds of screen (ADR-784).
 */
#define DRAW_SHOWN_WHOLE_STEPS 7600U

#define DRAW_SENT_SCENE "draw_sent"

static bool draw_sent_captured;

/* The program also looks for messages once its window is up, with nothing changed yet. */
static bool capture_draw_sent(void)
{
    if (display_traffic().posts < DRAW_SENT_CHANGES) {
        return false;
    }

    draw_sent_captured = true;
    gfx_suites_report_frame(DRAW_SENT_SCENE, display_desktop());
    gfx_suites_wait_for_capture_as_sent(DRAW_SENT_SCENE);

    return true;
}

/*
 * The program told to change a little of the screen now and then, over the
 * display driver: each change is a post of its own, of what changed and not
 * of the window around it. When it rests the screen is captured as those
 * posts left it, where a change that none of them told of is missing.
 */
static void run_draw_sent_suite(const SuiteContext *context)
{
    draw_sent_captured = false;
    user32_on_settled(capture_draw_sent);

    DisplayTraffic seen = run_draw_speed_suite(context);

    user32_on_settled(NULL);
    qemu_test_check("draw_sent_little", seen.small_posts >= DRAW_SENT_CHANGES &&
                                            seen.posts - seen.small_posts < DRAW_SENT_CHANGES);
    qemu_test_check("draw_sent_captured", draw_sent_captured);
}

/* The same with the whole screen filled each time: how long the driver takes to show it. */
static void run_draw_shown_whole_suite(const SuiteContext *context)
{
    DisplayTraffic seen = run_draw_speed_suite(context);

    qemu_test_check("draw_shown_whole", seen.pixels >= DRAW_SENT_CHANGES * 640U * 480U);
    qemu_test_check("draw_shown_quickly",
                    seen.waited <= (uint64_t) seen.posts * DRAW_SHOWN_WHOLE_STEPS);
}

/* Our shell at a change of the screen's mode (ADR-405), over the display driver and C:. */
static void run_display_shell_suite(const SuiteContext *context)
{
    /* One check a line, in the order the program makes them. */
    /* clang-format off */
    static const AppCheck shell_checks[] = {
        {"dshell_started", APP_DSHELL_STARTED},
        {"dshell_up", APP_DSHELL_UP},
        {"dshell_tip", APP_DSHELL_TIP},
        {"dshell_back", APP_DSHELL_BACK},
        {"dshell_ended", APP_DSHELL_ENDED},
        {"dshell_stack_balance", APP_DSHELL_STACK_BALANCE},
    };
    /* clang-format on */

    run_self_checking_application(context, shell_checks,
                                  sizeof(shell_checks) / sizeof(shell_checks[0]));
}

/* The shell's ways into Display Properties and its Control Panel (ADR-409). */
static void run_control_panel_suite(const SuiteContext *context)
{
    /* One check a line, in the order the program makes them. */
    /* clang-format off */
    static const AppCheck panel_checks[] = {
        {"cpanel_started", APP_CPANEL_STARTED},
        {"cpanel_desktop", APP_CPANEL_DESKTOP},
        {"cpanel_folder", APP_CPANEL_FOLDER},
        {"cpanel_again", APP_CPANEL_AGAIN},
        {"cpanel_opened", APP_CPANEL_OPENED},
        {"cpanel_up", APP_CPANEL_UP},
        {"cpanel_ended", APP_CPANEL_ENDED},
        {"cpanel_stack_balance", APP_CPANEL_STACK_BALANCE},
        {"cpanel_icon", APP_CPANEL_ICON},
    };
    /* clang-format on */

    run_volume_checks(context, panel_checks, sizeof(panel_checks) / sizeof(panel_checks[0]), 2,
                      false);
}

/* Display Properties, opened by CONTROL.EXE and driven from another process (ADR-408). */
static void run_display_properties_suite(const SuiteContext *context)
{
    /* One check a line, in the order the program makes them. */
    /* clang-format off */
    static const AppCheck properties_checks[] = {
        {"dprops_opened", APP_DPROPS_OPENED},
        {"dprops_sheet", APP_DPROPS_SHEET},
        {"dprops_background", APP_DPROPS_BACKGROUND},
        {"dprops_pattern", APP_DPROPS_PATTERN},
        {"dprops_settings", APP_DPROPS_SETTINGS},
        {"dprops_changed", APP_DPROPS_CHANGED},
        {"dprops_back", APP_DPROPS_BACK},
        {"dprops_closed", APP_DPROPS_CLOSED},
        {"dprops_stack_balance", APP_DPROPS_STACK_BALANCE},
        {"dprops_strip", APP_DPROPS_STRIP},
        {"dprops_preview", APP_DPROPS_PREVIEW},
        {"dprops_tile", APP_DPROPS_TILE},
        {"dprops_refused", APP_DPROPS_REFUSED},
    };
    /* clang-format on */

    run_self_checking_application(context, properties_checks,
                                  sizeof(properties_checks) / sizeof(properties_checks[0]));
}

/* Our COMCTL32's property sheet, tabs, trackbar and up-down (ADR-407). */
static void run_comctl32_sheet_suite(const SuiteContext *context)
{
    /* One check a line, in the order the program makes them. */
    /* clang-format off */
    static const AppCheck sheet_checks[] = {
        {"sheet_laid", APP_SHEET_LAID},
        {"sheet_first", APP_SHEET_FIRST},
        {"sheet_pages", APP_SHEET_PAGES},
        {"sheet_apply", APP_SHEET_APPLY},
        {"sheet_trackbar", APP_SHEET_TRACKBAR},
        {"sheet_wheel", APP_SHEET_WHEEL},
        {"sheet_updown", APP_SHEET_UPDOWN},
        {"sheet_ended", APP_SHEET_ENDED},
        {"sheet_modal", APP_SHEET_MODAL},
        {"sheet_stack_balance", APP_SHEET_STACK_BALANCE},
        {"sheet_tabs", APP_SHEET_TABS},
        {"sheet_by_handle", APP_SHEET_BY_HANDLE},
        {"sheet_cancel", APP_SHEET_CANCEL},
    };
    /* clang-format on */

    run_self_checking_application(context, sheet_checks,
                                  sizeof(sheet_checks) / sizeof(sheet_checks[0]));
}

/* The desktop's pattern (ADR-406): set, kept in WIN.INI and read back, taken away. */
static void run_desk_pattern_suite(const SuiteContext *context)
{
    static const AppCheck pattern_checks[] = {
        {"pattern_set", APP_PATTERN_SET},
        {"pattern_kept", APP_PATTERN_KEPT},
        {"pattern_none", APP_PATTERN_NONE},
        {"pattern_stack_balance", APP_PATTERN_STACK_BALANCE},
    };

    run_self_checking_application(context, pattern_checks,
                                  sizeof(pattern_checks) / sizeof(pattern_checks[0]));
}

/* The calls NT 4.0's 3D Pinball needs: MCI's (ADR-395), the screen's modes (ADR-405). */
static void run_pinball_calls_suite(const SuiteContext *context)
{
    static const AppCheck pinball_checks[] = {
        {"pinball_mci_open", APP_PINBALL_MCI_OPEN},
        {"pinball_mci_no_device", APP_PINBALL_MCI_NO_DEVICE},
        {"pinball_display", APP_PINBALL_DISPLAY},
        {"pinball_palette", APP_PINBALL_PALETTE},
        {"pinball_pal_colors", APP_PINBALL_PAL_COLORS},
        {"pinball_stack_balance", APP_PINBALL_STACK_BALANCE},
    };

    run_self_checking_application(context, pinball_checks,
                                  sizeof(pinball_checks) / sizeof(pinball_checks[0]));
}

/*
 * System sounds through MMTASK.EXE (ADR-390), over C: and the wave device:
 * five requests taken, the one made with no helper dropped.
 */
static void run_mmtask_suite(const SuiteContext *context)
{
    static const AppCheck mmtask_checks[] = {
        {"mmtask_ready", APP_MMTASK_READY},
        {"mmtask_one", APP_MMTASK_ONE},
        {"mmtask_beep", APP_MMTASK_BEEP},
        {"mmtask_quiet", APP_MMTASK_QUIET},
        {"mmtask_box", APP_MMTASK_BOX},
        {"mmtask_again", APP_MMTASK_AGAIN},
        {"mmtask_stack_balance", APP_MMTASK_STACK_BALANCE},
    };
    uint32_t before = system_sounds_delivered();

    run_wave_checks(context, mmtask_checks, sizeof(mmtask_checks) / sizeof(mmtask_checks[0]), 4);
    qemu_test_check("mmtask_delivered", system_sounds_delivered() - before == 5U);
}

/* Our DDRAW.DLL's exports and its DirectDraw object (ADR-480, ADR-481). */
static void run_ddraw_object_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_object_checks[] = {
        {"ddraw_enumerate", APP_DDRAW_OBJECT_ENUMERATE},
        {"ddraw_create", APP_DDRAW_OBJECT_CREATE},
        {"ddraw_interfaces", APP_DDRAW_OBJECT_INTERFACES},
        {"ddraw_direct3d", APP_DDRAW_OBJECT_DIRECT3D},
        {"ddraw_released", APP_DDRAW_OBJECT_RELEASED},
        {"ddraw_initialized", APP_DDRAW_OBJECT_INITIALIZED},
        {"ddraw_counts", APP_DDRAW_OBJECT_COUNTS},
        {"ddraw_unload", APP_DDRAW_OBJECT_UNLOAD},
        {"ddraw_image", APP_DDRAW_OBJECT_IMAGE},
        {"ddraw_stack_balance", APP_DDRAW_OBJECT_STACK_BALANCE},
    };

    run_self_checking_application(context, ddraw_object_checks,
                                  sizeof(ddraw_object_checks) / sizeof(ddraw_object_checks[0]));
}

/* What our DDRAW.DLL's object says about the display (ADR-482, ADR-483), over the driver. */
static void run_ddraw_display_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_display_checks[] = {
        {"ddraw_caps", APP_DDRAW_DISPLAY_CAPS},
        {"ddraw_caps_refused", APP_DDRAW_DISPLAY_CAPS_REFUSED},
        {"ddraw_video_memory", APP_DDRAW_DISPLAY_VIDEO_MEMORY},
        {"ddraw_display_mode", APP_DDRAW_DISPLAY_MODE},
        {"ddraw_modes", APP_DDRAW_DISPLAY_MODES},
        {"ddraw_modes_filtered", APP_DDRAW_DISPLAY_MODES_FILTERED},
        {"ddraw_levels", APP_DDRAW_DISPLAY_LEVELS},
        {"ddraw_exclusive", APP_DDRAW_DISPLAY_EXCLUSIVE},
        {"ddraw_display_stack_balance", APP_DDRAW_DISPLAY_STACK_BALANCE},
    };

    run_self_checking_application(context, ddraw_display_checks,
                                  sizeof(ddraw_display_checks) / sizeof(ddraw_display_checks[0]));
}

static void run_ddraw_surface_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_surface_checks[] = {
        {"ddraw_surface_level", APP_DDRAW_SURFACE_LEVEL},
        {"ddraw_surface_refused", APP_DDRAW_SURFACE_REFUSED},
        {"ddraw_surface_system", APP_DDRAW_SURFACE_SYSTEM},
        {"ddraw_surface_video", APP_DDRAW_SURFACE_VIDEO},
        {"ddraw_surface_primary", APP_DDRAW_SURFACE_PRIMARY},
        {"ddraw_surface_lock", APP_DDRAW_SURFACE_LOCK},
        {"ddraw_surface_counts", APP_DDRAW_SURFACE_COUNTS},
        {"ddraw_surface_ends", APP_DDRAW_SURFACE_ENDS},
        {"ddraw_surface_stack_balance", APP_DDRAW_SURFACE_STACK_BALANCE},
        {"ddraw_surface_later", APP_DDRAW_SURFACE_LATER},
    };

    run_self_checking_application(context, ddraw_surface_checks,
                                  sizeof(ddraw_surface_checks) / sizeof(ddraw_surface_checks[0]));
}

static void run_ddraw_blit_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_blit_checks[] = {
        {"ddraw_blit_fill", APP_DDRAW_BLIT_FILL},
        {"ddraw_blit_fill_refused", APP_DDRAW_BLIT_FILL_REFUSED},
        {"ddraw_blit_copy", APP_DDRAW_BLIT_COPY},
        {"ddraw_blit_overlap", APP_DDRAW_BLIT_OVERLAP},
        {"ddraw_blit_stretch", APP_DDRAW_BLIT_STRETCH},
        {"ddraw_blit_key", APP_DDRAW_BLIT_KEY},
        {"ddraw_blit_own_key", APP_DDRAW_BLIT_OWN_KEY},
        {"ddraw_blit_fast", APP_DDRAW_BLIT_FAST},
        {"ddraw_blit_refused", APP_DDRAW_BLIT_REFUSED},
        {"ddraw_blit_busy", APP_DDRAW_BLIT_BUSY},
        {"ddraw_blit_stack_balance", APP_DDRAW_BLIT_STACK_BALANCE},
    };

    run_self_checking_application(context, ddraw_blit_checks,
                                  sizeof(ddraw_blit_checks) / sizeof(ddraw_blit_checks[0]));
}

static void run_ddraw_chain_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_chain_checks[] = {
        {"ddraw_chain_refused", APP_DDRAW_CHAIN_REFUSED},
        {"ddraw_chain_made", APP_DDRAW_CHAIN_MADE},
        {"ddraw_chain_attached", APP_DDRAW_CHAIN_ATTACHED},
        {"ddraw_chain_two", APP_DDRAW_CHAIN_TWO},
        {"ddraw_chain_memory", APP_DDRAW_CHAIN_MEMORY},
        {"ddraw_chain_counts", APP_DDRAW_CHAIN_COUNTS},
        {"ddraw_chain_ends", APP_DDRAW_CHAIN_ENDS},
        {"ddraw_chain_stack_balance", APP_DDRAW_CHAIN_STACK_BALANCE},
    };

    run_self_checking_application(context, ddraw_chain_checks,
                                  sizeof(ddraw_chain_checks) / sizeof(ddraw_chain_checks[0]));
}

static void run_ddraw_stubs_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_stubs_checks[] = {
        {"ddraw_stubs_failed", APP_DDRAW_STUBS_FAILED},
        {"ddraw_stubs_unwritten", APP_DDRAW_STUBS_UNWRITTEN},
        {"ddraw_stubs_stack_balance", APP_DDRAW_STUBS_STACK_BALANCE},
    };

    run_self_checking_application(context, ddraw_stubs_checks,
                                  sizeof(ddraw_stubs_checks) / sizeof(ddraw_stubs_checks[0]));
}

/* DSOUND.DLL's program checks DirectX 3's answers with no wave device (ADR-484). */
static const AppCheck dsound_checks[] = {
    {"dsound_create", APP_DSOUND_CREATE},
    {"dsound_create_refused", APP_DSOUND_CREATE_REFUSED},
    {"dsound_enumerate", APP_DSOUND_ENUMERATE},
    {"dsound_enumerate_wide", APP_DSOUND_ENUMERATE_WIDE},
    {"dsound_unload", APP_DSOUND_UNLOAD},
    {"dsound_class_object", APP_DSOUND_CLASS_OBJECT},
    {"dsound_image", APP_DSOUND_IMAGE},
    {"dsound_stack_balance", APP_DSOUND_STACK_BALANCE},
};

static void run_dsound_none_suite(const SuiteContext *context)
{
    run_self_checking_application(context, dsound_checks,
                                  sizeof(dsound_checks) / sizeof(dsound_checks[0]));
}

/*
 * Over the Sound Blaster's start list, the device opened as DirectX 6 opened
 * the reference's (ADR-494); every buffer's record gone with its object.
 */
static void run_dsound_device_suite(const SuiteContext *context)
{
    static const AppCheck device_checks[] = {
        {"dsound_device_listed", APP_DSOUND_DEVICE_LISTED},
        {"dsound_device_opened", APP_DSOUND_DEVICE_OPENED},
        {"dsound_device_queried", APP_DSOUND_DEVICE_QUERIED},
        {"dsound_device_caps", APP_DSOUND_DEVICE_CAPS},
        {"dsound_device_levels", APP_DSOUND_DEVICE_LEVELS},
        {"dsound_device_made", APP_DSOUND_DEVICE_MADE},
        {"dsound_device_refused", APP_DSOUND_DEVICE_REFUSED},
        {"dsound_device_primary", APP_DSOUND_DEVICE_PRIMARY},
        {"dsound_device_controls", APP_DSOUND_DEVICE_CONTROLS},
        {"dsound_device_locked", APP_DSOUND_DEVICE_LOCKED},
        {"dsound_device_cursors", APP_DSOUND_DEVICE_CURSORS},
        {"dsound_device_3d", APP_DSOUND_DEVICE_3D},
        {"dsound_device_duplicated", APP_DSOUND_DEVICE_DUPLICATED},
        {"dsound_device_orphaned", APP_DSOUND_DEVICE_ORPHANED},
        {"dsound_device_stack_balance", APP_DSOUND_DEVICE_STACK_BALANCE},
    };

    run_wave_checks(context, device_checks, sizeof(device_checks) / sizeof(device_checks[0]), 2);
    qemu_test_check("dsound_buffers_freed", sound_buffers_live() == 0);
}

/* The arpeggio played once from a buffer of DSOUND.DLL's, its controls moved as it plays. */
static void run_dsound_play_suite(const SuiteContext *context)
{
    static const AppCheck play_checks[] = {
        {"dsound_play_made", APP_DSOUND_PLAY_MADE},
        {"dsound_play_moved", APP_DSOUND_PLAY_MOVED},
        {"dsound_play_ended", APP_DSOUND_PLAY_ENDED},
        {"dsound_play_controlled", APP_DSOUND_PLAY_CONTROLLED},
        {"dsound_play_stopped", APP_DSOUND_PLAY_STOPPED},
    };

    run_wave_checks(context, play_checks, sizeof(play_checks) / sizeof(play_checks[0]), 2);
    qemu_test_check("dsound_buffers_freed", sound_buffers_live() == 0);
}

/* The arpeggio streamed through a looping buffer refilled behind its play cursor. */
static void run_dsound_stream_suite(const SuiteContext *context)
{
    static const AppCheck stream_checks[] = {
        {"dsound_play_made", APP_DSOUND_PLAY_MADE},
        {"dsound_play_moved", APP_DSOUND_PLAY_MOVED},
        {"dsound_play_refilled", APP_DSOUND_PLAY_REFILLED},
        {"dsound_play_wrapped", APP_DSOUND_PLAY_WRAPPED},
        {"dsound_play_stopped", APP_DSOUND_PLAY_STOPPED},
    };

    run_wave_checks(context, stream_checks, sizeof(stream_checks) / sizeof(stream_checks[0]), 2);
    qemu_test_check("dsound_buffers_freed", sound_buffers_live() == 0);
}

static void run_ddraw_vblank_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_vblank_checks[] = {
        {"ddraw_vblank_frequency", APP_DDRAW_VBLANK_FREQUENCY},
        {"ddraw_vblank_status", APP_DDRAW_VBLANK_STATUS},
        {"ddraw_vblank_scan_line", APP_DDRAW_VBLANK_SCAN_LINE},
        {"ddraw_vblank_begin", APP_DDRAW_VBLANK_BEGIN},
        {"ddraw_vblank_end", APP_DDRAW_VBLANK_END},
        {"ddraw_vblank_order", APP_DDRAW_VBLANK_ORDER},
        {"ddraw_vblank_refused", APP_DDRAW_VBLANK_REFUSED},
        {"ddraw_vblank_no_object", APP_DDRAW_VBLANK_NO_OBJECT},
        {"ddraw_vblank_stack_balance", APP_DDRAW_VBLANK_STACK_BALANCE},
    };

    run_self_checking_application(context, ddraw_vblank_checks,
                                  sizeof(ddraw_vblank_checks) / sizeof(ddraw_vblank_checks[0]));
}

static void run_ddraw_mode_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_mode_checks[] = {
        {"ddraw_mode_level", APP_DDRAW_MODE_LEVEL},
        {"ddraw_mode_set", APP_DDRAW_MODE_SET},
        {"ddraw_mode_described", APP_DDRAW_MODE_DESCRIBED},
        {"ddraw_mode_probe", APP_DDRAW_MODE_PROBE},
        {"ddraw_mode_second_form", APP_DDRAW_MODE_SECOND_FORM},
        {"ddraw_mode_refused", APP_DDRAW_MODE_REFUSED},
        {"ddraw_mode_given_back", APP_DDRAW_MODE_GIVEN_BACK},
        {"ddraw_mode_not_held", APP_DDRAW_MODE_NOT_HELD},
        {"ddraw_mode_held_elsewhere", APP_DDRAW_MODE_HELD_ELSEWHERE},
        {"ddraw_mode_restored", APP_DDRAW_MODE_RESTORED},
        {"ddraw_mode_released", APP_DDRAW_MODE_RELEASED},
        {"ddraw_mode_stack_balance", APP_DDRAW_MODE_STACK_BALANCE},
    };

    run_self_checking_application(context, ddraw_mode_checks,
                                  sizeof(ddraw_mode_checks) / sizeof(ddraw_mode_checks[0]));
}

static void run_ddraw_lost_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_lost_checks[] = {
        {"ddraw_lost_setup", APP_DDRAW_LOST_SETUP},
        {"ddraw_lost_away", APP_DDRAW_LOST_AWAY},
        {"ddraw_lost_away_refused", APP_DDRAW_LOST_AWAY_REFUSED},
        {"ddraw_lost_again", APP_DDRAW_LOST_AGAIN},
        {"ddraw_lost_restored", APP_DDRAW_LOST_RESTORED},
        {"ddraw_lost_system_kept", APP_DDRAW_LOST_SYSTEM_KEPT},
        {"ddraw_lost_icon_fits", APP_DDRAW_LOST_ICON_FITS},
        {"ddraw_lost_came_back", APP_DDRAW_LOST_CAME_BACK},
        {"ddraw_lost_another", APP_DDRAW_LOST_ANOTHER},
        {"ddraw_lost_window_gone", APP_DDRAW_LOST_WINDOW_GONE},
        {"ddraw_lost_ended", APP_DDRAW_LOST_ENDED},
        {"ddraw_lost_stack_balance", APP_DDRAW_LOST_STACK_BALANCE},
    };

    run_self_checking_application(context, ddraw_lost_checks,
                                  sizeof(ddraw_lost_checks) / sizeof(ddraw_lost_checks[0]));
}

static void run_ddraw_gdi_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_gdi_checks[] = {
        {"ddraw_gdi_not_found", APP_DDRAW_GDI_NOT_FOUND},
        {"ddraw_gdi_normal_primary", APP_DDRAW_GDI_NORMAL_PRIMARY},
        {"ddraw_gdi_chain_front", APP_DDRAW_GDI_CHAIN_FRONT},
        {"ddraw_gdi_after_flip", APP_DDRAW_GDI_AFTER_FLIP},
        {"ddraw_gdi_flipped_to", APP_DDRAW_GDI_FLIPPED_TO},
        {"ddraw_gdi_flips_on", APP_DDRAW_GDI_FLIPS_ON},
        {"ddraw_gdi_lost", APP_DDRAW_GDI_LOST},
        {"ddraw_gdi_restored", APP_DDRAW_GDI_RESTORED},
        {"ddraw_gdi_ended", APP_DDRAW_GDI_ENDED},
        {"ddraw_gdi_stack_balance", APP_DDRAW_GDI_STACK_BALANCE},
    };

    run_self_checking_application(context, ddraw_gdi_checks,
                                  sizeof(ddraw_gdi_checks) / sizeof(ddraw_gdi_checks[0]));
}

static void run_ddraw_demo_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_demo_checks[] = {
        {"ddraw_demo_started", APP_DDRAW_DEMO_STARTED},
        {"ddraw_demo_drawn", APP_DDRAW_DEMO_DRAWN},
        {"ddraw_demo_ended", APP_DDRAW_DEMO_ENDED},
    };

    run_self_checking_application(context, ddraw_demo_checks,
                                  sizeof(ddraw_demo_checks) / sizeof(ddraw_demo_checks[0]));
}
#endif

/*
 * C: from the FAT server over the RAM disk (components/system/c_drive.system),
 * or, with three components, over the RAM disk the IDE disk's list falls back
 * to (c_drive_ide.system, ADR-194).
 */
static void run_fs_mount_suite(const SuiteContext *context, uint32_t components)
{
    static const AppCheck mount_checks[] = {
        {"fs_mount_present", APP_FS_MOUNT_PRESENT},
        {"fs_mount_missing", APP_FS_MOUNT_MISSING},
        {"fs_mount_free_space", APP_FS_MOUNT_FREE_SPACE},
        {"fs_mount_free_space_ex", APP_FS_MOUNT_FREE_SPACE_EX},
        {"fs_mount_drive_types", APP_FS_MOUNT_DRIVE_TYPES},
        {"fs_mount_volume", APP_FS_MOUNT_VOLUME},
        {"fs_mount_stack_balance", APP_FS_MOUNT_STACK_BALANCE},
    };

    run_volume_checks(context, mount_checks, sizeof(mount_checks) / sizeof(mount_checks[0]),
                      components, false);
}

/*
 * Mappings of files on C: (ADR-201), over the same list and disk as
 * fs.mount: once the program and its child have ended, every mapping, view
 * and file they held is given back.
 */
static void run_mapping_file_suite(const SuiteContext *context);

/*
 * ADR-269: LoadLibraryA of a 16-bit module, from C: and from the boot's
 * modules, answers as Windows 95's (W1 Q101CH32); a DOS program as before.
 */
static void run_foreign_library_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"ne_library", APP_FLIB_NE_LIBRARY}, {"ne_library_data", APP_FLIB_NE_LIBRARY_DATA},
        {"ne_program", APP_FLIB_NE_PROGRAM}, {"dos_program", APP_FLIB_DOS_PROGRAM},
        {"catalog", APP_FLIB_CATALOG},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/*
 * ADR-269: DOS programs on C: started with CreateProcessA run in the DOS host,
 * which checks its program against the file; the starter checks what Toolhelp
 * and the file show while each runs.
 */
static void run_foreign_drive_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"com", APP_FDRV_COM},
        {"mz", APP_FDRV_MZ},
        {"le", APP_FDRV_LE},
        {"seen", APP_FDRV_SEEN},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/*
 * ADR-273: DOS programs on C: started by a console program run in the DOS
 * host from C:\WINDOWS\SYSTEM, in the starter's console, and end with their
 * own codes.
 */
static void run_dos_console_parent_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_parent_com", APP_DOS_PARENT_COM},
        {"dos_parent_mz", APP_DOS_PARENT_MZ},
        {"dos_parent_high_codes", APP_DOS_PARENT_HIGH_CODES},
        {"dos_parent_mz_named_com", APP_DOS_PARENT_MZ_NAMED_COM},
        {"dos_parent_com_named_exe", APP_DOS_PARENT_COM_NAMED_EXE},
        {"dos_parent_title", APP_DOS_PARENT_TITLE},
        {"dos_parent_stack_balance", APP_DOS_PARENT_STACK_BALANCE},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/*
 * ADR-306: a DOS program's screen in a console program's console: video
 * memory seeded from the console's cells, the program's writes, line and
 * cursor brought back, the console its own size again.
 */
static void run_dos_screen_parent_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_screen_ran", APP_DOS_SCREEN_RAN},
        {"dos_screen_merged", APP_DOS_SCREEN_MERGED},
        {"dos_screen_attributes", APP_DOS_SCREEN_ATTRIBUTES},
        {"dos_screen_line", APP_DOS_SCREEN_LINE},
        {"dos_screen_cursor", APP_DOS_SCREEN_CURSOR},
        {"dos_screen_shape", APP_DOS_SCREEN_SHAPE},
        {"dos_screen_size", APP_DOS_SCREEN_SIZE},
        {"dos_screen_at_cursor", APP_DOS_SCREEN_AT_CURSOR},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/* ADR-309: the keys a console held before its DOS program started, read through INT 16h. */
static void run_dos_keys_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_keys_ran", APP_DOS_KEYS_RAN},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/* ADR-311: a DOS program run from C: by its name, its lines its own; with @p cd, D: is a CD's. */
static void run_dos_run_suite(const SuiteContext *context, bool cd)
{
    static const AppCheck checks[] = {
        {"dos_run_ended", APP_DOS_RUN_ENDED},
    };

    run_drive_checks(context, checks, sizeof(checks) / sizeof(checks[0]), cd ? 4 : 2, cd ? 2 : 1,
                     false, false);
}

/* The runner COMMAND.COM's tests use: the steps of a list, as D2's runner ran them. */
static void run_dos_command_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_command_steps", APP_DOS_COMMAND_STEPS},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/* ADR-319: DOS programs under names APPS.INF lists, their lines their own. */
static void run_dos_known_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_known_ran", APP_DOS_KNOWN_RAN},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

static void run_dos_pif_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_pif_ran", APP_DOS_PIF_RAN},
        {"dos_pif_deleted", APP_DOS_PIF_DELETED},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/* ADR-319: the DOS programs a list of starts names, each printing what it was given. */
static void run_dos_listed_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_listed_ran", APP_DOS_LISTED_RAN},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/* ADR-320: what a DOS program left on its screen at each of its endings, its lines its own. */
static void run_dos_endings_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_endings_ran", APP_DOS_ENDINGS_RAN},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/* ADR-315: a DOS program driven through the console it shares, its rows and files printed. */
static void run_dos_session_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_session_done", APP_DOS_SESSION_DONE},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/* ADR-310: DOS's character input, its echoes and its lines, with keys typed ahead. */
static void run_dos_chars_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_chars_ran", APP_DOS_CHARS_RAN},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/* ADR-332: 0Ah's template keys over the line before, with keys typed ahead. */
static void run_dos_template_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_template_ran", APP_DOS_TEMPLATE_RAN},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/* ADR-308: a console's raw keys, which a DOS host takes, kept apart from its input. */
static void run_console_raw_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"console_raw_not_input", APP_CONSOLE_RAW_NOT_INPUT},
        {"console_raw_taken", APP_CONSOLE_RAW_TAKEN},
        {"console_raw_viewer_only", APP_CONSOLE_RAW_VIEWER_ONLY},
        {"console_raw_apart", APP_CONSOLE_RAW_APART},
        {"console_raw_given_back", APP_CONSOLE_RAW_GIVEN_BACK},
        {"console_host_word", APP_CONSOLE_RAW_HOST_WORD},
        {"console_host_left", APP_CONSOLE_RAW_HOST_LEFT},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* ADR-277: a DOS program's files on C:, through the DOS host's handles and file table. */
static void run_dos_files_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_files_create", APP_DOS_FILES_CREATE},
        {"dos_files_read_back", APP_DOS_FILES_READ_BACK},
        {"dos_files_duplicate", APP_DOS_FILES_DUPLICATE},
        {"dos_files_read_only", APP_DOS_FILES_READ_ONLY},
        {"dos_files_size_date", APP_DOS_FILES_SIZE_DATE},
        {"dos_files_attributes", APP_DOS_FILES_ATTRIBUTES},
        {"dos_files_rename", APP_DOS_FILES_RENAME},
        {"dos_files_delete", APP_DOS_FILES_DELETE},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

#ifdef CONFIG_GUI
/*
 * ADR-278: a 16-bit Windows program from C: in W16HOST.EXE, its lines on the
 * boot's output; with @p cd, D: is a CD's.
 */
static void run_w16_run_suite(const SuiteContext *context, bool cd)
{
    static const AppCheck checks[] = {
        {"w16_started", APP_W16_RUN_STARTED},   {"w16_ended", APP_W16_RUN_ENDED},
        {"w16_code", APP_W16_RUN_CODE},         {"w16_keys", APP_W16_RUN_KEYS},
        {"w16_unlisted", APP_W16_RUN_UNLISTED}, {"w16_text", APP_W16_RUN_TEXT},
    };

    run_drive_checks(context, checks, sizeof(checks) / sizeof(checks[0]), cd ? 4 : 2, cd ? 2 : 1,
                     false, false);
}

/* ADR-515: a 16-bit module's icons taken from its file on C:, as a shell takes them. */
static void run_w16_extract_icon_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"w16_extract_count", APP_W16_EXTRACT_COUNT},
        {"w16_extract_places", APP_W16_EXTRACT_PLACES},
        {"w16_extract_numbered", APP_W16_EXTRACT_NUMBERED},
        {"w16_extract_both", APP_W16_EXTRACT_BOTH},
        {"w16_extract_file_info", APP_W16_EXTRACT_FILE_INFO},
        {"w16_extract_none", APP_W16_EXTRACT_NONE},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/* ADR-516: the frame 16-bit Solitaire makes, laid out and drawn as Windows 95's. */
static void run_w16_menu_edge_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"w16_menu_edge_client", APP_W16_MENU_EDGE_CLIENT},
        {"w16_menu_edge_hit", APP_W16_MENU_EDGE_HIT},
        {"w16_menu_edge_corner", APP_W16_MENU_EDGE_CORNER},
        {"w16_menu_edge_bare", APP_W16_MENU_EDGE_BARE},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* ADR-283: a 16-bit installer from C: watched to its box, which is answered, and its end. */
static void run_w16_watch_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"w16_watch_started", APP_W16_WATCH_STARTED},
        {"w16_watch_dialog", APP_W16_WATCH_DIALOG},
        {"w16_watch_progress", APP_W16_WATCH_PROGRESS},
        {"w16_watch_unpacked", APP_W16_WATCH_UNPACKED},
        {"w16_watch_box", APP_W16_WATCH_BOX},
        {"w16_watch_answered", APP_W16_WATCH_ANSWERED},
        {"w16_watch_ended", APP_W16_WATCH_ENDED},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/* One of Windows 95's 16-bit games run from C: and played a little (local). */
static void run_w16_game_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"w16_game_started", APP_W16_GAME_STARTED}, {"w16_game_window", APP_W16_GAME_WINDOW},
        {"w16_game_clicked", APP_W16_GAME_CLICKED}, {"w16_game_about", APP_W16_GAME_ABOUT},
        {"w16_game_ended", APP_W16_GAME_ENDED},     {"w16_game_kept", APP_W16_GAME_KEPT},
        {"w16_game_held", APP_W16_GAME_HELD},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/* A Write file handed to WordPad by Windows 95's WRITE.EXE through App Paths (local). */
static void run_write_readme_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"write_started", APP_WRITE_WATCH_STARTED}, {"write_handed", APP_WRITE_WATCH_HANDED},
        {"write_title", APP_WRITE_WATCH_TITLE},     {"write_text", APP_WRITE_WATCH_TEXT},
        {"write_closed", APP_WRITE_WATCH_CLOSED},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/* ADR-291: M1, Acrobat Reader 3.01's install from its self-extractor, held to W1's (local). */
static void run_acrobat_setup_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"install_started", APP_INSTALL_STARTED}, {"install_boxes", APP_INSTALL_BOXES},
        {"install_readme", APP_INSTALL_README},   {"install_ended", APP_INSTALL_ENDED},
        {"install_files", APP_INSTALL_FILES},     {"install_keys", APP_INSTALL_KEYS},
        {"install_values", APP_INSTALL_VALUES},   {"install_links", APP_INSTALL_LINKS},
        {"install_same", APP_INSTALL_SAME},       {"install_empty", APP_INSTALL_EMPTY},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/* ADR-283: a 16-bit program that deletes a list's files at its timer, watched from C:. */
static void run_w16_isdel_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"w16_isdel_started", APP_W16_ISDEL_STARTED},
        {"w16_isdel_window", APP_W16_ISDEL_WINDOW},
        {"w16_isdel_answered", APP_W16_ISDEL_ANSWERED},
        {"w16_isdel_deleted", APP_W16_ISDEL_DELETED},
        {"w16_isdel_list_gone", APP_W16_ISDEL_LIST_GONE},
        {"w16_isdel_done", APP_W16_ISDEL_DONE},
        {"w16_isdel_timed", APP_W16_ISDEL_TIMED},
        {"w16_isdel_ended", APP_W16_ISDEL_ENDED},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}
#endif

/* ADR-277: a DOS program's directories, searches and clock on C:. */
static void run_dos_dirs_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_dirs_directory", APP_DOS_DIRS_DIRECTORY},
        {"dos_dirs_relative", APP_DOS_DIRS_RELATIVE},
        {"dos_dirs_search", APP_DOS_DIRS_SEARCH},
        {"dos_dirs_dta", APP_DOS_DIRS_DTA},
        {"dos_dirs_temporary", APP_DOS_DIRS_TEMPORARY},
        {"dos_dirs_drive", APP_DOS_DIRS_DRIVE},
        {"dos_dirs_clock", APP_DOS_DIRS_CLOCK},
        {"dos_dirs_remove", APP_DOS_DIRS_REMOVE},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/* ADR-269: with no DOS host anywhere, a DOS program is no program, as before. */
static void run_foreign_no_host_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"no_host", APP_FDRV_NO_HOST},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/*
 * ADR-269: a 16-bit Windows program on C: runs in the Win16 host, its file
 * held as a 32-bit program's is; only a kernel with windows starts it. And
 * ShellExecuteA runs a .COM in the DOS host.
 */
static void run_foreign_ne_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"ne", APP_FDRV_NE},
        {"shell_com", APP_FDRV_SHELL_COM},
        {"ne_tail", APP_FDRV_NE_TAIL},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
}

/*
 * ADR-267: a process's own descriptor table, as a VM host uses it. Only the
 * program sees its segments, so the checks are its own.
 */
static void run_process_ldt_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"far_call", APP_LDT_FAR_CALL},   {"rights", APP_LDT_RIGHTS},
        {"refused", APP_LDT_REFUSED},     {"all_or_none", APP_LDT_ALL_OR_NONE},
        {"kept", APP_LDT_KEPT},           {"nulled", APP_LDT_NULLED},
        {"preempted", APP_LDT_PREEMPTED}, {"grown", APP_LDT_GROWN},
        {"child", APP_LDT_CHILD},         {"taken", APP_LDT_TAKEN},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/*
 * ADR-268: faults from 16-bit code reach the program's frames on the flat
 * stack its thread names, with what a VM host needs to serve them.
 */
static void run_process_ldt_fault_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"int21", APP_LDTF_INT21},           {"privileged", APP_LDTF_PRIVILEGED},
        {"breakpoint", APP_LDTF_BREAKPOINT}, {"went_on", APP_LDTF_WENT_ON},
        {"stale_cs", APP_LDTF_STALE_CS},     {"gate", APP_LDTF_GATE},
        {"field", APP_LDTF_FIELD},           {"kernel", APP_LDTF_KERNEL},
        {"absent", APP_LDTF_ABSENT},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/*
 * ADR-271: a process's own low megabyte, given and given back, so
 * space_destroyed holds its table and its frames too.
 */
static void run_vm86_low_memory_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"given", APP_V86L_GIVEN},     {"zeroed", APP_V86L_ZEROED}, {"writable", APP_V86L_WRITABLE},
        {"bounded", APP_V86L_BOUNDED}, {"again", APP_V86L_AGAIN},   {"child", APP_V86L_CHILD},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/*
 * A tick may find a thread in the kernel's code, which runs with interrupts
 * on (ADR-351); what it may not do is switch that thread away more often than
 * it found one there (ADR-352).
 */
static bool kernel_ticks_accounted(const SchedulerStats *stats)
{
    return stats->kernel_preemptions <= stats->kernel_ticks;
}

/*
 * ADR-270: real-mode code in virtual-8086 mode. Every tick of the spin landed
 * in ring 3: one counted for the kernel would mean the mode was taken for it.
 */
static void run_vm86_run_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"not_run", APP_V86R_NOT_RUN},     {"registers", APP_V86R_REGISTERS},
        {"interrupt", APP_V86R_INTERRUPT}, {"port", APP_V86R_PORT},
        {"halt", APP_V86R_HALT},           {"fault", APP_V86R_FAULT},
        {"preempted", APP_V86R_PREEMPTED}, {"breakpoint", APP_V86R_BREAKPOINT},
    };

    scheduler_reset_stats();
    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
    qemu_test_check("timer_kernel_ticks", kernel_ticks_accounted(scheduler_stats()));
}

/*
 * ADR-270: the guest's interrupt flag, kept virtual by the monitor while the
 * real one stays on, so a spin after CLI is preempted like any other.
 */
static void run_vm86_flags_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"pushf", APP_V86F_PUSHF}, {"popf", APP_V86F_POPF}, {"pushfd", APP_V86F_PUSHFD},
        {"iret", APP_V86F_IRET},   {"kept", APP_V86F_KEPT}, {"cli_spin", APP_V86F_CLI_SPIN},
        {"given", APP_V86F_GIVEN}, {"step", APP_V86F_STEP},
    };

    scheduler_reset_stats();
    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
    qemu_test_check("timer_kernel_ticks", kernel_ticks_accounted(scheduler_stats()));
}

/*
 * ADR-303: a run with a deadline, ended at the first return to the guest
 * past it, and the interrupt window, which ends it when the guest turns its
 * interrupts on: one instruction after an STI, at once after a POPF or IRET.
 */
static void run_vm86_stopped_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"deadline", APP_V86S_DEADLINE},
        {"past", APP_V86S_PAST},
        {"sti", APP_V86S_STI},
        {"popf", APP_V86S_POPF},
        {"iret", APP_V86S_IRET},
        {"sti_cli", APP_V86S_STI_CLI},
        {"on", APP_V86S_ON},
        {"hidden", APP_V86S_HIDDEN},
        {"nested", APP_V86S_NESTED},
        {"untimed", APP_V86S_UNTIMED},
    };

    scheduler_reset_stats();
    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
    qemu_test_check("timer_kernel_ticks", kernel_ticks_accounted(scheduler_stats()));
}

/*
 * ADR-334: a VM host's protected-mode code, run through the process's own
 * descriptor table until it faults or its deadline comes.
 */
static void run_vm86_protected_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"registers", APP_PRUN_REGISTERS},
        {"interrupts", APP_PRUN_INTERRUPTS},
        {"privileged", APP_PRUN_PRIVILEGED},
        {"gate", APP_PRUN_GATE},
        {"page", APP_PRUN_PAGE},
        {"absent", APP_PRUN_ABSENT},
        {"refused", APP_PRUN_REFUSED},
        {"nulled", APP_PRUN_NULLED},
        {"deadline", APP_PRUN_DEADLINE},
        {"past", APP_PRUN_PAST},
        {"step", APP_PRUN_STEP},
        {"popf", APP_PRUN_POPF},
        {"flat", APP_PRUN_FLAT},
        {"threads", APP_PRUN_THREADS},
        {"not_run", APP_PRUN_NOT_RUN},
    };

    scheduler_reset_stats();
    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
    qemu_test_check("timer_kernel_ticks", kernel_ticks_accounted(scheduler_stats()));
}

/*
 * ADR-358: a mapping's pages as a DOS program's video memory. The program
 * ends while one shows that has no handle and no view left.
 */
static void run_vm86_video_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"none", APP_V86V_NONE}, {"shown", APP_V86V_SHOWN},     {"moved", APP_V86V_MOVED},
        {"end", APP_V86V_END},   {"closed", APP_V86V_CLOSED},   {"own", APP_V86V_OWN},
        {"held", APP_V86V_HELD}, {"refused", APP_V86V_REFUSED},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* ADR-269: a DOS program of the boot's modules runs in the DOS host too, with no drive. */
static void run_foreign_catalog_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"catalog", APP_FDRV_CATALOG},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

static void run_mapping_file_suite(const SuiteContext *context)
{
    static const AppCheck mapfile_checks[] = {
        {"mapfile_fill", APP_MAPFILE_FILL},
        {"mapfile_sizes", APP_MAPFILE_SIZES},
        {"mapfile_write_back", APP_MAPFILE_WRITE_BACK},
        {"mapfile_held", APP_MAPFILE_HELD},
        {"mapfile_views", APP_MAPFILE_VIEWS},
        {"mapfile_exit", APP_MAPFILE_EXIT},
        {"mapfile_copy", APP_MAPFILE_COPY},
        {"mapfile_read_into", APP_MAPFILE_READ_INTO},
        {"mapfile_two_maps", APP_MAPFILE_TWO_MAPS},
        {"mapfile_stack_balance", APP_MAPFILE_STACK_BALANCE},
    };
    uint32_t objects = shared_objects_live(shared_objects_machine());

    run_volume_checks(context, mapfile_checks, sizeof(mapfile_checks) / sizeof(mapfile_checks[0]),
                      2, false);
    qemu_test_check("mappings_released", shared_objects_live(shared_objects_machine()) == objects &&
                                             shared_views_live(shared_views_machine()) == 0);
}

/*
 * Programs started from their files on C: (ADR-200), over fs.mount's list
 * and the programs disk: once every child has ended, nothing they held is
 * left open.
 */
static void run_disk_programs_suite(const SuiteContext *context)
{
    static const AppCheck disk_checks[] = {
        {"diskprog_full", APP_DISKPROG_FULL},
        {"diskprog_relative", APP_DISKPROG_RELATIVE},
        {"diskprog_search", APP_DISKPROG_SEARCH},
        {"diskprog_application_name", APP_DISKPROG_APPNAME},
        {"diskprog_library", APP_DISKPROG_LIBRARY},
        {"diskprog_refused", APP_DISKPROG_REFUSED},
        {"diskprog_busy", APP_DISKPROG_BUSY},
        {"diskprog_stack_balance", APP_DISKPROG_STACK_BALANCE},
        {"diskprog_load_library", APP_DISKPROG_LOAD_LIBRARY},
        {"diskprog_load_imports", APP_DISKPROG_LOAD_IMPORTS},
        {"diskprog_handle_path", APP_DISKPROG_HANDLE_PATH},
        {"diskprog_windows", APP_DISKPROG_WINDOWS},
        {"diskprog_same_path", APP_DISKPROG_SAME_PATH},
        {"diskprog_blanks", APP_DISKPROG_BLANKS},
    };

    run_volume_checks(context, disk_checks, sizeof(disk_checks) / sizeof(disk_checks[0]), 2, false);
}

/*
 * C: offered and never mounted (ADR-183), over the same list and disk as
 * fs.mount: the kernel is told not to mount what is offered, as in a boot
 * whose init mounts it, and the program asks before anyone has.
 */
static void run_fs_unmounted_suite(const SuiteContext *context)
{
    static const AppCheck unmounted_checks[] = {
        {"fs_unmounted_names", APP_FS_UNMOUNTED_NAMES},
        {"fs_unmounted_files", APP_FS_UNMOUNTED_FILES},
        {"fs_unmounted_volume", APP_FS_UNMOUNTED_VOLUME},
        {"fs_unmounted_stack_balance", APP_FS_UNMOUNTED_STACK_BALANCE},
    };

    volume_set_automount(false);
    run_volume_checks(context, unmounted_checks,
                      sizeof(unmounted_checks) / sizeof(unmounted_checks[0]), 2, false);
}

/*
 * D: the CD-ROM drive beside C: (ADR-466), over c_drive_cd: the RAM disk and
 * the FAT server for C:, the ATAPI component and the CD server for D:, with
 * a disc in the secondary channel's master, or none for fs.cd_empty.
 */
static void run_fs_cd_suite(const SuiteContext *context)
{
    static const AppCheck cd_checks[] = {
        {"fs_cd_list", APP_FS_CD_LIST},
        {"fs_cd_read", APP_FS_CD_READ},
        {"fs_cd_big", APP_FS_CD_BIG},
        {"fs_cd_names", APP_FS_CD_NAMES},
        {"fs_cd_refused", APP_FS_CD_REFUSED},
        {"fs_cd_volume", APP_FS_CD_VOLUME},
        {"fs_cd_stack_balance", APP_FS_CD_STACK_BALANCE},
        {"fs_cd_type", APP_FS_CD_TYPE},
        {"fs_cd_many", APP_FS_CD_MANY},
    };

    run_drive_checks(context, cd_checks, sizeof(cd_checks) / sizeof(cd_checks[0]), 4, 2, false,
                     false);
}

static void run_fs_cd_empty_suite(const SuiteContext *context)
{
    static const AppCheck empty_checks[] = {
        {"fs_cd_empty_names", APP_FS_CD_EMPTY_NAMES},
        {"fs_cd_empty_volume", APP_FS_CD_EMPTY_VOLUME},
        {"fs_cd_empty_stack_balance", APP_FS_CD_EMPTY_STACK_BALANCE},
        {"fs_cd_empty_type", APP_FS_CD_EMPTY_TYPE},
    };

    run_drive_checks(context, empty_checks, sizeof(empty_checks) / sizeof(empty_checks[0]), 4, 2,
                     false, false);
}

/* The same list with its disc changed under the program, as the test's script changes it. */
static void run_fs_cd_change_suite(const SuiteContext *context)
{
    static const AppCheck change_checks[] = {
        {"fs_cd_change_swapped", APP_FS_CD_CHANGE_SWAPPED},
        {"fs_cd_change_new", APP_FS_CD_CHANGE_NEW},
        {"fs_cd_change_back", APP_FS_CD_CHANGE_BACK},
        {"fs_cd_change_stack_balance", APP_FS_CD_CHANGE_STACK_BALANCE},
    };

    run_drive_checks(context, change_checks, sizeof(change_checks) / sizeof(change_checks[0]), 4, 2,
                     false, false);
}

#ifdef CONFIG_GUI
/* The CD-ROM drive in the shell (ADR-467), over c_drive_cd with a disc in, SHELL.EXE beside it. */
static void run_gui_cd_drive_suite(const SuiteContext *context)
{
    static const AppCheck shell_checks[] = {
        {"gui_cd_drive_info", APP_GUI_CD_DRIVE_INFO},
        {"gui_cd_drive_tree", APP_GUI_CD_DRIVE_TREE},
        {"gui_cd_drive_row", APP_GUI_CD_DRIVE_ROW},
    };

    run_drive_checks(context, shell_checks, sizeof(shell_checks) / sizeof(shell_checks[0]), 4, 2,
                     false, false);
}
#endif

/*
 * C: unmounted and mounted again by the program, named init to be let
 * (ADR-183), over the same list and disk as fs.mount.
 */
static void run_fs_remount_suite(const SuiteContext *context)
{
    static const AppCheck remount_checks[] = {
        {"fs_remount_before", APP_FS_REMOUNT_BEFORE},
        {"fs_remount_unmounted", APP_FS_REMOUNT_UNMOUNTED},
        {"fs_remount_mounted", APP_FS_REMOUNT_MOUNTED},
        {"fs_remount_stale", APP_FS_REMOUNT_STALE},
        {"fs_remount_stack_balance", APP_FS_REMOUNT_STACK_BALANCE},
    };

    run_volume_checks_as(context, remount_checks,
                         sizeof(remount_checks) / sizeof(remount_checks[0]), 2, false, true);
}

/* C:'s sectors through VWIN32 (ADR-601), over the same list and disk as fs.mount. */
static void run_vwin32_read_suite(const SuiteContext *context)
{
    static const AppCheck read_checks[] = {
        {"vwin32_read_boot", APP_VWIN32_READ_BOOT},
        {"vwin32_read_open_file", APP_VWIN32_READ_OPEN_FILE},
        {"vwin32_read_long", APP_VWIN32_READ_LONG},
        {"vwin32_read_end", APP_VWIN32_READ_END},
        {"vwin32_read_stack_balance", APP_VWIN32_READ_STACK_BALANCE},
    };

    run_volume_checks(context, read_checks, sizeof(read_checks) / sizeof(read_checks[0]), 2, false);
}

/* The same volume written under locks (ADR-602), once by a child that never unlocks it. */
static void run_vwin32_write_suite(const SuiteContext *context)
{
    static const AppCheck write_checks[] = {
        {"vwin32_write_open_file", APP_VWIN32_WRITE_OPEN_FILE},
        {"vwin32_write_directory", APP_VWIN32_WRITE_DIRECTORY},
        {"vwin32_write_free_space", APP_VWIN32_WRITE_FREE_SPACE},
        {"vwin32_write_long", APP_VWIN32_WRITE_LONG},
        {"vwin32_write_ini", APP_VWIN32_WRITE_INI},
        {"vwin32_write_watched", APP_VWIN32_WRITE_WATCHED},
        {"vwin32_write_ended", APP_VWIN32_WRITE_ENDED},
        {"vwin32_write_stack_balance", APP_VWIN32_WRITE_STACK_BALANCE},
        {"vwin32_write_beside", APP_VWIN32_WRITE_BESIDE},
    };

    run_volume_checks(context, write_checks, sizeof(write_checks) / sizeof(write_checks[0]), 2,
                      false);
}

/*
 * An empty D: partitioned and formatted (ADR-602), over c_drive_d_ide's four
 * components: C: is the RAM disk's, D: an IDE disk with nothing on it.
 */
static void run_vwin32_disk_suite(const SuiteContext *context)
{
    static const AppCheck disk_checks[] = {
        {"vwin32_disk_blank", APP_VWIN32_DISK_BLANK},
        {"vwin32_disk_unlocked", APP_VWIN32_DISK_UNLOCKED},
        {"vwin32_disk_whole", APP_VWIN32_DISK_WHOLE},
        {"vwin32_disk_record", APP_VWIN32_DISK_RECORD},
        {"vwin32_disk_parameters", APP_VWIN32_DISK_PARAMETERS},
        {"vwin32_disk_formatted", APP_VWIN32_DISK_FORMATTED},
        {"vwin32_disk_file", APP_VWIN32_DISK_FILE},
        {"vwin32_disk_again", APP_VWIN32_DISK_AGAIN},
        {"vwin32_disk_stack_balance", APP_VWIN32_DISK_STACK_BALANCE},
        {"vwin32_disk_kept_shape", APP_VWIN32_DISK_KEPT_SHAPE},
        {"vwin32_disk_ini_in_memory", APP_VWIN32_DISK_INI_IN_MEMORY},
        {"vwin32_disk_ini_on_disk", APP_VWIN32_DISK_INI_ON_DISK},
    };

    run_drive_checks(context, disk_checks, sizeof(disk_checks) / sizeof(disk_checks[0]), 4, 2,
                     false, false);
}

/*
 * INI files on C: (ADR-191), over the same list and disk as fs.mount, by a
 * program named init so it can unmount C: and mount it again.
 */
static void run_fs_profile_suite(const SuiteContext *context)
{
    static const AppCheck profile_checks[] = {
        {"fs_profile_cache", APP_FS_PROFILE_CACHE},
        {"fs_profile_evict", APP_FS_PROFILE_EVICT},
        {"fs_profile_missing", APP_FS_PROFILE_MISSING},
        {"fs_profile_deleted", APP_FS_PROFILE_DELETED},
        {"fs_profile_stand_in", APP_FS_PROFILE_STAND_IN},
        {"fs_profile_unmount", APP_FS_PROFILE_UNMOUNT},
        {"fs_profile_stack_balance", APP_FS_PROFILE_STACK_BALANCE},
        {"fs_profile_cut", APP_FS_PROFILE_CUT},
        {"fs_profile_by_time", APP_FS_PROFILE_BY_TIME},
        {"fs_profile_new", APP_FS_PROFILE_NEW},
    };

    run_volume_checks_as(context, profile_checks,
                         sizeof(profile_checks) / sizeof(profile_checks[0]), 2, false, true);
}

/* ADR-286: a section written into a file of blank lines only goes first. */
static void run_profile_blank_suite(const SuiteContext *context)
{
    static const AppCheck blank_checks[] = {
        {"profile_blank_first", APP_PROFILE_BLANK_FIRST},
        {"profile_blank_read", APP_PROFILE_BLANK_READ},
        {"profile_blank_other", APP_PROFILE_BLANK_OTHER},
    };

    run_volume_checks(context, blank_checks, sizeof(blank_checks) / sizeof(blank_checks[0]), 2,
                      false);
}

/*
 * A profile call's thread ended while it waits for the toy server, which
 * holds its read: the lock it held is given back, and the server is told
 * the close of what it had open (ADR-191).
 */
static void run_fs_profile_killed_suite(const SuiteContext *context)
{
    static const AppCheck killed_checks[] = {
        {"profile_killed_held", APP_PROFILE_KILLED_HELD},
        {"profile_killed_after", APP_PROFILE_KILLED_AFTER},
        {"profile_killed_stack_balance", APP_PROFILE_KILLED_STACK_BALANCE},
    };

    volume_set_automount(false);
    run_volume_checks(context, killed_checks, sizeof(killed_checks) / sizeof(killed_checks[0]), 1,
                      false);
}

/*
 * Files on C: (ADR-179), over the same list and disk as fs.mount, or, with
 * three components, over the IDE disk's list (ADR-194).
 */
static void run_fs_files_suite(const SuiteContext *context, uint32_t components)
{
    static const AppCheck files_checks[] = {
        {"fs_files_create", APP_FS_FILES_CREATE},
        {"fs_files_read", APP_FS_FILES_READ},
        {"fs_files_dispositions", APP_FS_FILES_DISPOSITIONS},
        {"fs_files_sharing", APP_FS_FILES_SHARING},
        {"fs_files_end", APP_FS_FILES_END},
        {"fs_files_duplicate", APP_FS_FILES_DUPLICATE},
        {"fs_files_disk_file", APP_FS_FILES_DISK_FILE},
        {"fs_files_child_end", APP_FS_FILES_CHILD_END},
        {"fs_files_locks", APP_FS_FILES_LOCKS},
        {"fs_files_copy", APP_FS_FILES_COPY},
        {"fs_files_nul", APP_FS_FILES_NUL},
        {"fs_files_lfile", APP_FS_FILES_LFILE},
        {"fs_files_hfile", APP_FS_FILES_HFILE},
        {"fs_files_temp", APP_FS_FILES_TEMP},
        {"fs_files_devices", APP_FS_FILES_DEVICES},
        {"fs_files_stack_balance", APP_FS_FILES_STACK_BALANCE},
    };

    run_volume_checks(context, files_checks, sizeof(files_checks) / sizeof(files_checks[0]),
                      components, false);
}

/* Files found and opened on C: (Q70FIO sp and of), over the same list and disk as fs.mount. */
static void run_fs_opens_suite(const SuiteContext *context)
{
    static const AppCheck opens_checks[] = {
        {"fs_opens_search", APP_FS_OPENS_SEARCH},
        {"fs_opens_openfile", APP_FS_OPENS_OPENFILE},
        {"fs_opens_nobuffer", APP_FS_OPENS_NOBUFFER},
        {"fs_opens_narrowed", APP_FS_OPENS_NARROWED},
        {"fs_opens_overlapped", APP_FS_OPENS_OVERLAPPED},
        {"fs_opens_delete", APP_FS_OPENS_DELETE},
        {"fs_opens_many", APP_FS_OPENS_MANY},
        {"fs_opens_stack_balance", APP_FS_OPENS_STACK_BALANCE},
        {"fs_opens_template", APP_FS_OPENS_TEMPLATE},
    };

    run_volume_checks(context, opens_checks, sizeof(opens_checks) / sizeof(opens_checks[0]), 2,
                      false);
}

/*
 * D: beside C: (ADR-195): c_drive_d_ide's four components, C: on the RAM disk
 * and D: on the primary slave, both served and ready.
 */
static void run_fs_d_suite(const SuiteContext *context)
{
    /* One check a line, in the order the program makes them. */
    /* clang-format off */
    static const AppCheck d_checks[] = {
        {"fs_d_drives", APP_FS_D_DRIVES},
        {"fs_d_drive_strings", APP_FS_D_DRIVE_STRINGS},
        {"fs_d_volume", APP_FS_D_VOLUME},
        {"fs_d_files", APP_FS_D_FILES},
        {"fs_d_across", APP_FS_D_ACROSS},
        {"fs_d_current", APP_FS_D_CURRENT},
        {"fs_d_long", APP_FS_D_LONG},
        {"fs_d_full", APP_FS_D_FULL},
        {"fs_d_copy_full", APP_FS_D_COPY_FULL},
        {"fs_d_root", APP_FS_D_ROOT},
        {"fs_d_full_directory", APP_FS_D_FULL_DIRECTORY},
        {"fs_d_relative", APP_FS_D_RELATIVE},
        {"fs_d_stack_balance", APP_FS_D_STACK_BALANCE},
    };
    /* clang-format on */

    run_drive_checks(context, d_checks, sizeof(d_checks) / sizeof(d_checks[0]), 4, 2, false, false);
}

/* Directories and names on C: (ADR-179), over the same list and disk as fs.mount. */
static void run_fs_dirs_suite(const SuiteContext *context)
{
    static const AppCheck dirs_checks[] = {
        {"fs_dirs_make", APP_FS_DIRS_MAKE},
        {"fs_dirs_current", APP_FS_DIRS_CURRENT},
        {"fs_dirs_remove", APP_FS_DIRS_REMOVE},
        {"fs_dirs_delete", APP_FS_DIRS_DELETE},
        {"fs_dirs_move", APP_FS_DIRS_MOVE},
        {"fs_dirs_attributes", APP_FS_DIRS_ATTRIBUTES},
        {"fs_dirs_children", APP_FS_DIRS_CHILDREN},
        {"fs_dirs_names", APP_FS_DIRS_NAMES},
        {"fs_dirs_stack_balance", APP_FS_DIRS_STACK_BALANCE},
    };

    run_volume_checks(context, dirs_checks, sizeof(dirs_checks) / sizeof(dirs_checks[0]), 2, false);
}

/* Searches on C: (ADR-179), over the same list and disk as fs.mount. */
static void run_fs_find_suite(const SuiteContext *context)
{
    static const AppCheck find_checks[] = {
        {"fs_find_made", APP_FS_FIND_MADE},
        {"fs_find_listing", APP_FS_FIND_LISTING},
        {"fs_find_patterns", APP_FS_FIND_PATTERNS},
        {"fs_find_stack_balance", APP_FS_FIND_STACK_BALANCE},
    };

    run_volume_checks(context, find_checks, sizeof(find_checks) / sizeof(find_checks[0]), 2, false);
}

/* File times on C: (ADR-179), over the same list and disk as fs.mount. */
static void run_fs_times_suite(const SuiteContext *context)
{
    static const AppCheck times_checks[] = {
        {"fs_times_set", APP_FS_TIMES_SET},
        {"fs_times_close", APP_FS_TIMES_CLOSE},
        {"fs_times_kept", APP_FS_TIMES_KEPT},
        {"fs_times_find", APP_FS_TIMES_FIND},
        {"fs_times_information", APP_FS_TIMES_INFORMATION},
        {"fs_times_refusals", APP_FS_TIMES_REFUSALS},
        {"fs_times_always", APP_FS_TIMES_ALWAYS},
        {"fs_times_made", APP_FS_TIMES_MADE},
        {"fs_times_flushed", APP_FS_TIMES_FLUSHED},
        {"fs_times_duplicate", APP_FS_TIMES_DUPLICATE},
        {"fs_times_clock", APP_FS_TIMES_CLOCK},
        {"fs_times_stack_balance", APP_FS_TIMES_STACK_BALANCE},
    };

    run_volume_checks(context, times_checks, sizeof(times_checks) / sizeof(times_checks[0]), 2,
                      false);
}

static void run_w95stubs_checks(const SuiteContext *context)
{
    static const AppCheck w95stubs_checks[] = {
        {"w95stubs_answers", APP_W95STUBS_ANSWERS},
        {"w95stubs_errors", APP_W95STUBS_ERRORS},
        {"w95stubs_stack_balance", APP_W95STUBS_STACK_BALANCE},
        {"w95stubs_invalid", APP_W95STUBS_INVALID},
    };

    run_self_checking_application(context, w95stubs_checks,
                                  sizeof(w95stubs_checks) / sizeof(w95stubs_checks[0]));
}

static void run_advapi32_w95stubs_checks(const SuiteContext *context)
{
    static const AppCheck advstubs_checks[] = {
        {"advstubs_answers", APP_ADVSTUBS_ANSWERS},
        {"advstubs_true_pair", APP_ADVSTUBS_TRUE_PAIR},
        {"advstubs_errors", APP_ADVSTUBS_ERRORS},
        {"advstubs_unwritten", APP_ADVSTUBS_UNWRITTEN},
        {"advstubs_stack_balance", APP_ADVSTUBS_STACK_BALANCE},
        {"advstubs_service_and_wide", APP_ADVSTUBS_SERVICE_AND_WIDE},
    };

    run_self_checking_application(context, advstubs_checks,
                                  sizeof(advstubs_checks) / sizeof(advstubs_checks[0]));
}

/* CPUID leaf 1's EDX, read apart from cpu_tsc_reported (cpu_tsc_probe.S). */
uint32_t cpu_tsc_leaf1_edx_for_test(void);

#define CPUID_EDX_TSC 0x00000010U

/*
 * The counter program; and whether the kernel reads time by a timestamp
 * counter is the CPU's own TSC bit, which QEMU's 486 leaves clear beside
 * others it sets (ADR-416).
 */
static void run_perfcounter_checks(const SuiteContext *context)
{
    static const AppCheck perfcounter_checks[] = {
        {"perfcounter_frequency", APP_PERFCOUNTER_FREQUENCY},
        {"perfcounter_monotonic", APP_PERFCOUNTER_MONOTONIC},
        {"perfcounter_fine", APP_PERFCOUNTER_FINE},
        {"perfcounter_rate", APP_PERFCOUNTER_RATE},
        {"perfcounter_bad_buffer", APP_PERFCOUNTER_BAD_BUFFER},
        {"perfcounter_stack_balance", APP_PERFCOUNTER_STACK_BALANCE},
    };

    run_self_checking_application(context, perfcounter_checks,
                                  sizeof(perfcounter_checks) / sizeof(perfcounter_checks[0]));
    qemu_test_check("perfcounter_tsc_as_cpuid",
                    cpu_tsc_reported() == ((cpu_tsc_leaf1_edx_for_test() & CPUID_EDX_TSC) != 0U));
}

/*
 * ADR-416: the same program, its reads made once the timestamp counter's rate
 * is measured; they read no PIT. Its few reads before (the program's start)
 * stay under the bound, a mutant's thousands do not.
 */
#define PERFCOUNTER_PIT_READS_MAX 200U
#define PERFCOUNTER_SAMPLES 64U
#define PERFCOUNTER_AGREED_MIN 48U

/* Channel 0's own count into the current period, read with interrupts off. */
static uint32_t pit_now(uint32_t *divisor)
{
    uint32_t flags = cpu_interrupts_save();
    uint32_t counted = pit_elapsed(divisor);

    cpu_interrupts_restore(flags);

    return counted;
}

/*
 * The counter's reading of the current period beside the PIT's own count,
 * read together with interrupts off, a sixteenth of a period apart over four
 * periods: how many agree within an eighth of a period. Between samples the
 * timer's interrupts are taken (the suite runs with them off), so each period
 * begins for the counter too; a sample at a period's end, its interrupt not
 * yet taken, may not agree.
 */
static uint32_t tsc_agreements(void)
{
    uint32_t agreed = 0;

    irq_window_enter();
    for (uint32_t sample = 0; sample < PERFCOUNTER_SAMPLES; sample++) {
        uint32_t flags = cpu_interrupts_save();
        uint32_t divisor;
        uint32_t by_tsc = 0;
        bool measured = scheduler_tsc_into_period(&by_tsc);
        uint32_t by_pit = pit_elapsed(&divisor);

        cpu_interrupts_restore(flags);

        uint32_t apart = by_tsc > by_pit ? by_tsc - by_pit : by_pit - by_tsc;

        if (measured && apart < divisor / 8U) {
            agreed++;
        }
        for (;;) {
            uint32_t now = pit_now(&divisor);
            uint32_t moved = now >= by_pit ? now - by_pit : now + divisor - by_pit;

            if (moved >= divisor / 16U) {
                break;
            }
        }
    }
    irq_window_leave();

    return agreed;
}

static void run_perfcounter_tsc_checks(const SuiteContext *context)
{
    uint32_t reads = pit_reads();
    uint32_t divisor;

    run_perfcounter_checks(context);
    qemu_test_check("perfcounter_tsc_measured", scheduler_tsc_measured());
    qemu_test_check("perfcounter_no_pit", pit_reads() - reads < PERFCOUNTER_PIT_READS_MAX);

    reads = pit_reads();
    (void) pit_now(&divisor);
    qemu_test_check("perfcounter_pit_counted", pit_reads() == reads + 1U);
    qemu_test_check("perfcounter_tsc_agrees", tsc_agreements() >= PERFCOUNTER_AGREED_MIN);
}

static void run_system_locales_checks(const SuiteContext *context)
{
    static const AppCheck locales_checks[] = {
        {"syslocales_installed", APP_SYSLOCALES_INSTALLED},
        {"syslocales_supported", APP_SYSLOCALES_SUPPORTED},
        {"syslocales_stopped", APP_SYSLOCALES_STOPPED},
        {"syslocales_refused", APP_SYSLOCALES_REFUSED},
        {"syslocales_stopped_in_key", APP_SYSLOCALES_STOPPED_IN_KEY},
        {"syslocales_stack_balance", APP_SYSLOCALES_STACK_BALANCE},
    };

    run_self_checking_application(context, locales_checks,
                                  sizeof(locales_checks) / sizeof(locales_checks[0]));
}

/*
 * The timer at its fastest, so that ticks come inside SuspendThread itself: at
 * a hundred a second one in some thousand calls was cut there.
 */
static void run_suspend_checks(const SuiteContext *context)
{
    uint32_t asked = scheduler_stress();
    static const AppCheck suspend_checks[] = {
        {"suspend_counts", APP_SUSPEND_COUNTS},
        {"suspend_stopped", APP_SUSPEND_STOPPED},
        {"suspend_waiting", APP_SUSPEND_WAITING},
        {"suspend_unstarted", APP_SUSPEND_UNSTARTED},
        {"suspend_often", APP_SUSPEND_OFTEN},
        {"suspend_own", APP_SUSPEND_OWN},
        {"suspend_ended", APP_SUSPEND_ENDED},
        {"suspend_stack_balance", APP_SUSPEND_STACK_BALANCE},
    };

    scheduler_set_stress(PIT_STRESS_MAX);
    run_self_checking_application(context, suspend_checks,
                                  sizeof(suspend_checks) / sizeof(suspend_checks[0]));
    scheduler_set_stress(asked);
}

static void run_badptr_checks(const SuiteContext *context)
{
    static const AppCheck badptr_checks[] = {
        {"badptr_read", APP_BADPTR_READ},
        {"badptr_write", APP_BADPTR_WRITE},
        {"badptr_code", APP_BADPTR_CODE},
        {"badptr_stack_balance", APP_BADPTR_STACK_BALANCE},
    };

    run_self_checking_application(context, badptr_checks,
                                  sizeof(badptr_checks) / sizeof(badptr_checks[0]));
}

static void run_privheap_checks(const SuiteContext *context)
{
    static const AppCheck privheap_checks[] = {
        {"privheap_growable", APP_PRIVHEAP_GROWABLE},
        {"privheap_bounded", APP_PRIVHEAP_BOUNDED},
        {"privheap_destroy", APP_PRIVHEAP_DESTROY},
        {"privheap_validate", APP_PRIVHEAP_VALIDATE},
        {"privheap_critsec", APP_PRIVHEAP_CRITSEC},
        {"privheap_far", APP_PRIVHEAP_FAR},
        {"privheap_stack_balance", APP_PRIVHEAP_STACK_BALANCE},
    };

    run_self_checking_application(context, privheap_checks,
                                  sizeof(privheap_checks) / sizeof(privheap_checks[0]));
}

static void run_procsetup_checks(const SuiteContext *context)
{
    static const AppCheck procsetup_checks[] = {
        {"procsetup_pseudo", APP_PROCSETUP_PSEUDO},
        {"procsetup_duplicate", APP_PROCSETUP_DUPLICATE},
        {"procsetup_handle_count", APP_PROCSETUP_HANDLE_COUNT},
        {"procsetup_modes", APP_PROCSETUP_MODES},
        {"procsetup_command_line_w", APP_PROCSETUP_COMMAND_LINE_W},
        {"procsetup_debug_string", APP_PROCSETUP_DEBUG_STRING},
        {"procsetup_stack_balance", APP_PROCSETUP_STACK_BALANCE},
        {"procsetup_process_wait", APP_PROCSETUP_PROCESS_WAIT},
    };

    run_self_checking_application(context, procsetup_checks,
                                  sizeof(procsetup_checks) / sizeof(procsetup_checks[0]));
}

static void run_spawn_checks(const SuiteContext *context)
{
    static const AppCheck spawn_checks[] = {
        {"spawn_ended", APP_SPAWN_ENDED},
        {"spawn_running", APP_SPAWN_RUNNING},
        {"spawn_refused", APP_SPAWN_REFUSED},
        {"spawn_command_only", APP_SPAWN_COMMAND_ONLY},
        {"spawn_faulted", APP_SPAWN_FAULTED},
        {"spawn_many", APP_SPAWN_MANY},
        {"spawn_command_line", APP_SPAWN_COMMAND_LINE},
        {"spawn_left_behind", APP_SPAWN_LEFT_BEHIND},
        {"spawn_stack_balance", APP_SPAWN_STACK_BALANCE},
        {"spawn_startup", APP_SPAWN_STARTUP},
        {"spawn_environment", APP_SPAWN_ENVIRONMENT},
        {"spawn_directory", APP_SPAWN_DIRECTORY},
        {"spawn_inherit", APP_SPAWN_INHERIT},
        {"spawn_duplicate", APP_SPAWN_DUPLICATE},
        {"spawn_terminate", APP_SPAWN_TERMINATE},
        {"spawn_suspended", APP_SPAWN_SUSPENDED},
    };

    run_self_checking_application(context, spawn_checks,
                                  sizeof(spawn_checks) / sizeof(spawn_checks[0]));
}

static void run_spawn_control_checks(const SuiteContext *context)
{
    static const AppCheck control_checks[] = {
        {"spawn_winexec", APP_SPAWN_CONTROL_WINEXEC},
        {"spawn_loadmodule", APP_SPAWN_CONTROL_LOADMODULE},
        {"spawn_control_stack_balance", APP_SPAWN_CONTROL_STACK_BALANCE},
        {"spawn_open", APP_SPAWN_CONTROL_OPEN},
        {"spawn_pool", APP_SPAWN_CONTROL_POOL},
        {"spawn_slot_kept", APP_SPAWN_CONTROL_SLOT_KEPT},
        {"spawn_wait_held", APP_SPAWN_CONTROL_WAIT_HELD},
        {"spawn_thread_handle", APP_SPAWN_CONTROL_THREAD_HANDLE},
        {"spawn_long_line", APP_SPAWN_CONTROL_LONG_LINE},
    };

    run_self_checking_application(context, control_checks,
                                  sizeof(control_checks) / sizeof(control_checks[0]));
}

static void run_sysmisc_checks(const SuiteContext *context)
{
    static const AppCheck sysmisc_checks[] = {
        {"sysmisc_interlocked", APP_SYSMISC_INTERLOCKED},
        {"sysmisc_move", APP_SYSMISC_MOVE},
        {"sysmisc_thread_calls", APP_SYSMISC_THREAD_CALLS},
        {"sysmisc_locale", APP_SYSMISC_LOCALE},
        {"sysmisc_dbcs", APP_SYSMISC_DBCS},
        {"sysmisc_string_pointer", APP_SYSMISC_STRING_POINTER},
        {"sysmisc_string_pointer_w", APP_SYSMISC_STRING_POINTER_W},
        {"sysmisc_file_size", APP_SYSMISC_FILE_SIZE},
        {"sysmisc_zero", APP_SYSMISC_ZERO},
        {"sysmisc_stack_balance", APP_SYSMISC_STACK_BALANCE},
    };

    run_self_checking_application(context, sysmisc_checks,
                                  sizeof(sysmisc_checks) / sizeof(sysmisc_checks[0]));
}

static void run_ordinals_checks(const SuiteContext *context)
{
    static const AppCheck ordinals_checks[] = {
        {"k32_ordinals_bound", APP_K32ORD_BOUND},
        {"k32_ordinals_called", APP_K32ORD_CALLED},
        {"k32_ordinals_stack_balance", APP_K32ORD_STACK_BALANCE},
    };

    run_self_checking_application(context, ordinals_checks,
                                  sizeof(ordinals_checks) / sizeof(ordinals_checks[0]));
}

static void run_thunks_checks(const SuiteContext *context)
{
    static const AppCheck thunks_checks[] = {
        {"k32_thunks_attach", APP_THUNKS_ATTACH},
        {"k32_thunks_refused", APP_THUNKS_REFUSED},
        {"k32_thunks_reasons", APP_THUNKS_REASONS},
        {"k32_thunks_map_fix", APP_THUNKS_MAP_FIX},
        {"k32_thunks_stack_balance", APP_THUNKS_STACK_BALANCE},
        {"k32_thunks_stubs", APP_THUNKS_STUBS},
    };

    run_self_checking_application(context, thunks_checks,
                                  sizeof(thunks_checks) / sizeof(thunks_checks[0]));
}

static void run_selectors_checks(const SuiteContext *context)
{
    static const AppCheck selectors_checks[] = {
        {"k32_selectors_map", APP_SELECTORS_MAP},
        {"k32_selectors_map_in_frame", APP_SELECTORS_MAP_IN_FRAME},
        {"k32_selectors_unmap", APP_SELECTORS_UNMAP},
        {"k32_selectors_unmap_array", APP_SELECTORS_UNMAP_ARRAY},
        {"k32_selectors_no_lock", APP_SELECTORS_NO_LOCK},
    };

    run_self_checking_application(context, selectors_checks,
                                  sizeof(selectors_checks) / sizeof(selectors_checks[0]));
}

static void run_events_checks(const SuiteContext *context)
{
    static const AppCheck events_checks[] = {
        {"events_unnamed", APP_EVENTS_UNNAMED},
        {"events_manual", APP_EVENTS_MANUAL},
        {"events_automatic", APP_EVENTS_AUTOMATIC},
        {"events_calls", APP_EVENTS_CALLS},
        {"events_calls_wake", APP_EVENTS_CALLS_WAKE},
        {"events_calls_leave", APP_EVENTS_CALLS_LEAVE},
        {"events_wake", APP_EVENTS_WAKE},
        {"events_named", APP_EVENTS_NAMED},
        {"events_close", APP_EVENTS_CLOSE},
        {"events_stack_balance", APP_EVENTS_STACK_BALANCE},
        {"events_pulse", APP_EVENTS_PULSE},
    };

    run_self_checking_application(context, events_checks,
                                  sizeof(events_checks) / sizeof(events_checks[0]));
    qemu_test_check("events_calls_released", thread_calls_live() == 0);
}

static void run_toolhelp_checks(const SuiteContext *context)
{
    static const AppCheck toolhelp_checks[] = {
        {"toolhelp_self", APP_K32_TOOLHELP_SELF},     {"toolhelp_child", APP_K32_TOOLHELP_CHILD},
        {"toolhelp_frozen", APP_K32_TOOLHELP_FROZEN}, {"toolhelp_sizes", APP_K32_TOOLHELP_SIZES},
        {"toolhelp_end", APP_K32_TOOLHELP_END},       {"toolhelp_closed", APP_K32_TOOLHELP_CLOSED},
    };

    run_self_checking_application(context, toolhelp_checks,
                                  sizeof(toolhelp_checks) / sizeof(toolhelp_checks[0]));
}

static void run_stack_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"stack_header", APP_STACK_HEADER},   {"stack_reserved", APP_STACK_RESERVED},
        {"stack_buffer", APP_STACK_BUFFER},   {"stack_deep", APP_STACK_DEEP},
        {"stack_threads", APP_STACK_THREADS}, {"stack_other", APP_STACK_OTHER},
        {"stack_ends", APP_STACK_ENDS},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

static void run_mapping_checks(const SuiteContext *context)
{
    static const AppCheck mapping_checks[] = {
        {"mapping_anonymous", APP_MAPPING_ANONYMOUS},
        {"mapping_views", APP_MAPPING_VIEWS},
        {"mapping_refusals", APP_MAPPING_REFUSALS},
        {"mapping_named", APP_MAPPING_NAMED},
        {"mapping_close", APP_MAPPING_CLOSE},
        {"mapping_stack_balance", APP_MAPPING_STACK_BALANCE},
        {"mapping_offsets", APP_MAPPING_OFFSETS},
        {"mapping_large", APP_MAPPING_LARGE},
    };

    run_self_checking_application(context, mapping_checks,
                                  sizeof(mapping_checks) / sizeof(mapping_checks[0]));
}

static void run_atoms_checks(const SuiteContext *context)
{
    static const AppCheck atoms_checks[] = {
        {"atoms_global", APP_ATOMS_GLOBAL},
        {"atoms_integer", APP_ATOMS_INTEGER},
        {"atoms_local", APP_ATOMS_LOCAL},
        {"atoms_short_buffer", APP_ATOMS_SHORT_BUFFER},
        {"atoms_stack_balance", APP_ATOMS_STACK_BALANCE},
        {"atoms_wide", APP_ATOMS_WIDE},
    };

    run_self_checking_application(context, atoms_checks,
                                  sizeof(atoms_checks) / sizeof(atoms_checks[0]));
}

static void run_registry_checks(const SuiteContext *context)
{
    static const AppCheck registry_checks[] = {
        {"registry_keys", APP_REGISTRY_KEYS},
        {"registry_values", APP_REGISTRY_VALUES},
        {"registry_listing", APP_REGISTRY_LISTING},
        {"registry_refusals", APP_REGISTRY_REFUSALS},
        {"registry_defaults", APP_REGISTRY_DEFAULTS},
        {"registry_multiple", APP_REGISTRY_MULTIPLE},
        {"registry_deleted", APP_REGISTRY_DELETED},
        {"registry_stack_balance", APP_REGISTRY_STACK_BALANCE},
    };

    run_self_checking_application(context, registry_checks,
                                  sizeof(registry_checks) / sizeof(registry_checks[0]));
}

static void run_systime_checks(const SuiteContext *context)
{
    static const AppCheck systime_checks[] = {
        {"systime_zone", APP_SYSTIME_ZONE},
        {"systime_system", APP_SYSTIME_SYSTEM},
        {"systime_file_time", APP_SYSTIME_FILE_TIME},
        {"systime_refused", APP_SYSTIME_REFUSED},
        {"systime_dos_carried", APP_SYSTIME_DOS_CARRIED},
        {"systime_set", APP_SYSTIME_SET},
        {"systime_stack_balance", APP_SYSTIME_STACK_BALANCE},
    };

    run_self_checking_application(context, systime_checks,
                                  sizeof(systime_checks) / sizeof(systime_checks[0]));
}

static void run_nlsmore_checks(const SuiteContext *context)
{
    static const AppCheck nlsmore_checks[] = {
        {"nlsmore_types", APP_NLSMORE_TYPES},
        {"nlsmore_map", APP_NLSMORE_MAP},
        {"nlsmore_valid", APP_NLSMORE_VALID},
        {"nlsmore_stack_balance", APP_NLSMORE_STACK_BALANCE},
    };

    run_self_checking_application(context, nlsmore_checks,
                                  sizeof(nlsmore_checks) / sizeof(nlsmore_checks[0]));
}

static void run_k32_wordpad_checks(const SuiteContext *context)
{
    static const AppCheck wordpad_checks[] = {
        {"k32_wordpad_version", APP_K32_WORDPAD_VERSION},
        {"k32_wordpad_dates", APP_K32_WORDPAD_DATES},
        {"k32_wordpad_times", APP_K32_WORDPAD_TIMES},
        {"k32_wordpad_numbers", APP_K32_WORDPAD_NUMBERS},
        {"k32_wordpad_stack_balance", APP_K32_WORDPAD_STACK_BALANCE},
    };

    run_self_checking_application(context, wordpad_checks,
                                  sizeof(wordpad_checks) / sizeof(wordpad_checks[0]));
}

static void run_files2_checks(const SuiteContext *context)
{
    static const AppCheck files2_checks[] = {
        {"files2_paths", APP_FILES2_PATHS},
        {"files2_disk", APP_FILES2_DISK},
        {"files2_console", APP_FILES2_CONSOLE},
        {"files2_processes", APP_FILES2_PROCESSES},
        {"files2_console_w", APP_FILES2_CONSOLE_W},
        {"files2_stack_balance", APP_FILES2_STACK_BALANCE},
    };

    run_self_checking_application(context, files2_checks,
                                  sizeof(files2_checks) / sizeof(files2_checks[0]));
}

static void run_console_checks(const SuiteContext *context)
{
    static const AppCheck console_checks[] = {
        {"console_open", APP_CONSOLE_OPEN},
        {"console_modes", APP_CONSOLE_MODES},
        {"console_write", APP_CONSOLE_WRITE},
        {"console_info", APP_CONSOLE_INFO},
        {"console_title", APP_CONSOLE_TITLE},
        {"console_text", APP_CONSOLE_TEXT},
        {"console_fill", APP_CONSOLE_FILL},
        {"console_scroll", APP_CONSOLE_SCROLL},
        {"console_cells", APP_CONSOLE_CELLS},
        {"console_buffers", APP_CONSOLE_BUFFERS},
        {"console_close", APP_CONSOLE_CLOSE},
        {"console_con_names", APP_CONSOLE_CON_NAMES},
        {"console_stack_balance", APP_CONSOLE_STACK_BALANCE},
    };

    run_self_checking_application(context, console_checks,
                                  sizeof(console_checks) / sizeof(console_checks[0]));
}

static void run_console_input_checks(const SuiteContext *context)
{
    static const AppCheck console_input_checks[] = {
        {"console_input_records", APP_CONSOLE_INPUT_RECORDS},
        {"console_input_wait", APP_CONSOLE_INPUT_WAIT},
        {"console_input_cooked", APP_CONSOLE_INPUT_COOKED},
        {"console_input_raw", APP_CONSOLE_INPUT_RAW},
        {"console_input_end", APP_CONSOLE_INPUT_END},
        {"console_input_constants", APP_CONSOLE_INPUT_CONSTANTS},
        {"console_input_stack_balance", APP_CONSOLE_INPUT_STACK_BALANCE},
    };

    run_self_checking_application(context, console_input_checks,
                                  sizeof(console_input_checks) / sizeof(console_input_checks[0]));
}

static void run_console_life_checks(const SuiteContext *context)
{
    static const AppCheck console_life_checks[] = {
        {"console_life_alloc_refused", APP_CONSOLE_LIFE_ALLOC_REFUSED},
        {"console_life_free", APP_CONSOLE_LIFE_FREE},
        {"console_life_alloc", APP_CONSOLE_LIFE_ALLOC},
        {"console_life_children", APP_CONSOLE_LIFE_CHILDREN},
        {"console_life_inherit", APP_CONSOLE_LIFE_INHERIT},
        {"console_life_handlers", APP_CONSOLE_LIFE_HANDLERS},
        {"console_life_stack_balance", APP_CONSOLE_LIFE_STACK_BALANCE},
    };

    run_self_checking_application(context, console_life_checks,
                                  sizeof(console_life_checks) / sizeof(console_life_checks[0]));
}

/* How a process got its console, asked with 0xF02C (ADR-272). */
static const AppCheck console_origin_checks[] = {
    {"origin_start", APP_ORIGIN_START},
    {"origin_shared", APP_ORIGIN_SHARED},
    {"origin_own", APP_ORIGIN_OWN},
    {"origin_detached", APP_ORIGIN_DETACHED},
    {"origin_freed", APP_ORIGIN_FREED},
    {"origin_allocated", APP_ORIGIN_ALLOCATED},
    {"origin_stack_balance", APP_ORIGIN_STACK_BALANCE},
};

static void run_console_origin_checks(const SuiteContext *context)
{
    run_self_checking_application(context, console_origin_checks,
                                  sizeof(console_origin_checks) / sizeof(console_origin_checks[0]));
}

static void run_console_ctrl_checks(const SuiteContext *context)
{
    static const AppCheck console_ctrl_checks[] = {
        {"console_ctrl_handler", APP_CONSOLE_CTRL_HANDLER},
        {"console_ctrl_order", APP_CONSOLE_CTRL_ORDER},
        {"console_ctrl_default", APP_CONSOLE_CTRL_DEFAULT},
        {"console_ctrl_ignored", APP_CONSOLE_CTRL_IGNORED},
        {"console_ctrl_bad", APP_CONSOLE_CTRL_BAD},
        {"console_ctrl_stack_balance", APP_CONSOLE_CTRL_STACK_BALANCE},
    };

    run_self_checking_application(context, console_ctrl_checks,
                                  sizeof(console_ctrl_checks) / sizeof(console_ctrl_checks[0]));
}

/* The console's own input, or the boot's bytes when it gave some. */
static void run_console_shown_checks(const SuiteContext *context, bool input_file)
{
    const AppCheck console_shown_checks[] = {
        {"shown_outputs", APP_SHOWN_OUTPUTS},
        input_file ? (AppCheck) {"shown_input_file", APP_SHOWN_INPUT_FILE}
                   : (AppCheck) {"shown_input_console", APP_SHOWN_INPUT_CONSOLE},
        {"shown_title", APP_SHOWN_TITLE},
        {"shown_half", APP_SHOWN_HALF},
        {"shown_stack_balance", APP_SHOWN_STACK_BALANCE},
    };

    spawn_shown = true;
    run_self_checking_application(context, console_shown_checks,
                                  sizeof(console_shown_checks) / sizeof(console_shown_checks[0]));
    spawn_shown = false;
}

#ifdef CONFIG_GUI
/*
 * Whether the window system holds nothing. Each kind it still holds is named
 * first, so that a leak seen once in a loaded run says what leaked.
 */
static bool gui_nothing_live(void)
{
    User32LiveKind kinds[USER32_LIVE_KINDS];
    size_t count = user32_live_kinds(kinds);
    bool nothing = true;

    for (size_t index = 0; index < count; index++) {
        if (kinds[index].count != 0) {
            serial_write("GUI_LIVE: ");
            serial_write(kinds[index].name);
            serial_write(" ");
            serial_write_dec(kinds[index].count);
            serial_putc('\n');
            nothing = false;
        }
    }
    return nothing;
}

/*
 * A console's view ends with the console and the program it was made for,
 * as soon as both have gone: nothing else of the run is left to end it.
 */
static void check_view_ended(void)
{
    qemu_test_check("view_ended", programs_running_count() == 0);
}

/* A key typed with keybd_event while the typist waits reaches another thread's window. */
static void run_gui_keybd_wake_checks(const SuiteContext *context)
{
    static const AppCheck keybd_wake_checks[] = {
        {"keybd_wake_reached", APP_KEYBD_WAKE_REACHED},
        {"keybd_wake_ended", APP_KEYBD_WAKE_ENDED},
    };

    run_self_checking_application(context, keybd_wake_checks,
                                  sizeof(keybd_wake_checks) / sizeof(keybd_wake_checks[0]));
}

/* SHELL.EXE's folder windows on the shell's disk, worked by a program that reads what it did. */
static void run_folder_keys_checks(const SuiteContext *context)
{
    static const AppCheck keys_checks[] = {
        {"folder_keys_browse", APP_FOLDER_KEYS_BROWSE},
        {"folder_keys_make", APP_FOLDER_KEYS_MAKE},
        {"folder_keys_delete", APP_FOLDER_KEYS_DELETE},
        {"folder_keys_open", APP_FOLDER_KEYS_OPEN},
        {"folder_keys_program", APP_FOLDER_KEYS_PROGRAM},
        {"folder_keys_select", APP_FOLDER_KEYS_SELECT},
        {"folder_keys_closed", APP_FOLDER_KEYS_CLOSED},
    };

    run_volume_checks(context, keys_checks, sizeof(keys_checks) / sizeof(keys_checks[0]), 2, false);
}

/* Windows 95's REGEDIT from C:\WINDOWS, its files written and read on C:. */
static void run_gui_regedit_checks(const SuiteContext *context)
{
    static const AppCheck regedit_checks[] = {
        {"regedit_started", APP_REGEDIT_STARTED},   {"regedit_opened", APP_REGEDIT_OPENED},
        {"regedit_made", APP_REGEDIT_MADE},         {"regedit_modified", APP_REGEDIT_MODIFIED},
        {"regedit_exported", APP_REGEDIT_EXPORTED}, {"regedit_imported", APP_REGEDIT_IMPORTED},
        {"regedit_connect", APP_REGEDIT_CONNECT},   {"regedit_print", APP_REGEDIT_PRINT},
        {"regedit_closed", APP_REGEDIT_CLOSED},
    };

    run_volume_checks(context, regedit_checks, sizeof(regedit_checks) / sizeof(regedit_checks[0]),
                      2, false);
}

/* A modal dialog's owner, disabled by its caller, active again when the dialog ends. */
static void run_gui_end_dialog_owner_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"end_owner_ran", APP_GUI_END_OWNER_RAN},
        {"end_owner_active", APP_GUI_END_OWNER_ACTIVE},
        {"end_owner_box", APP_GUI_END_OWNER_BOX},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* Compressed DIBs, RLE8 and RLE4, as Paint's tool strip is one. */
static void run_gui_dib_rle_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"rle_set_dibits", APP_GUI_RLE_SET_DIBITS},
        {"rle_stretch", APP_GUI_RLE_STRETCH},
        {"rle_no_section", APP_GUI_RLE_NO_SECTION},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* SetWindowPlacement with a normal rectangle off the work area, as Paint places its frame. */
static void run_gui_placement_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"placement_default", APP_GUI_PLACEMENT_DEFAULT},
        {"placement_far", APP_GUI_PLACEMENT_FAR},
        {"placement_kept", APP_GUI_PLACEMENT_KEPT},
        {"placement_made_minimized", APP_GUI_PLACEMENT_MADE_MINIMIZED},
        {"placement_icon_opens", APP_GUI_PLACEMENT_ICON_OPENS},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* A child destroyed from its parent's WM_DESTROY, as MFC's frames destroy their bars. */
static void run_gui_destroy_family_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"family_destroyed_inside", APP_GUI_FAMILY_INSIDE},
        {"family_order", APP_GUI_FAMILY_ORDER},
        {"family_gone", APP_GUI_FAMILY_GONE},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

/* The desktop's wallpaper set from a bitmap file on C: (ADR-254). */
static void run_gui_wallpaper_checks(const SuiteContext *context)
{
    static const AppCheck wallpaper_checks[] = {
        {"gui_wall_tiled", APP_GUI_WALL_TILED},
        {"gui_wall_told", APP_GUI_WALL_TOLD},
        {"gui_wall_kept", APP_GUI_WALL_KEPT},
        {"gui_wall_centred", APP_GUI_WALL_CENTRED},
        {"gui_wall_missing", APP_GUI_WALL_MISSING},
        {"gui_wall_removed", APP_GUI_WALL_REMOVED},
        {"gui_wall_painted", APP_GUI_WALL_PAINTED},
        {"gui_wall_clipped", APP_GUI_WALL_CLIPPED},
        {"gui_wall_quiet", APP_GUI_WALL_QUIET},
        {"gui_wall_ini", APP_GUI_WALL_INI},
        {"gui_wall_absent_tiles", APP_GUI_WALL_ABSENT_TILES},
    };

    run_volume_checks(context, wallpaper_checks,
                      sizeof(wallpaper_checks) / sizeof(wallpaper_checks[0]), 2, false);
}

/* Windows 95's WordPad started from C: with its RICHEDIT view, and closed again (ADR-256). */
static void run_gui_wordpad_start_checks(const SuiteContext *context)
{
    static const AppCheck wordpad_checks[] = {
        {"wordpad_started", APP_WORDPAD_STARTED},
        {"wordpad_untitled", APP_WORDPAD_UNTITLED},
        {"wordpad_editor", APP_WORDPAD_EDITOR},
        {"wordpad_closed", APP_WORDPAD_CLOSED},
    };

    run_volume_checks(context, wordpad_checks, sizeof(wordpad_checks) / sizeof(wordpad_checks[0]),
                      2, false);
}

/* WordPad's RTF and text saved and opened again, a new document, README.TXT opened (ADR-256). */
static void run_gui_wordpad_files_checks(const SuiteContext *context)
{
    static const AppCheck wordpad_checks[] = {
        {"wordpad_started", APP_WORDPAD_STARTED}, {"files_saved", APP_WORDPAD_FILES_SAVED},
        {"files_new", APP_WORDPAD_FILES_NEW},     {"files_opened", APP_WORDPAD_FILES_OPENED},
        {"files_text", APP_WORDPAD_FILES_TEXT},   {"files_readme", APP_WORDPAD_FILES_README},
        {"wordpad_closed", APP_WORDPAD_CLOSED},
    };

    run_volume_checks(context, wordpad_checks, sizeof(wordpad_checks) / sizeof(wordpad_checks[0]),
                      2, false);
}

/* WordPad's Date and Time: today in every format, the short date inserted (ADR-256). */
static void run_gui_wordpad_insert_checks(const SuiteContext *context)
{
    static const AppCheck wordpad_checks[] = {
        {"wordpad_started", APP_WORDPAD_STARTED},
        {"insert_listed", APP_WORDPAD_INSERT_LISTED},
        {"insert_inserted", APP_WORDPAD_INSERT_INSERTED},
        {"wordpad_closed", APP_WORDPAD_CLOSED},
    };

    run_volume_checks(context, wordpad_checks, sizeof(wordpad_checks) / sizeof(wordpad_checks[0]),
                      2, false);
}

/* WordPad's styles, Paragraph, Tabs and bullets, read back from the RTF saved (ADR-256). */
static void run_gui_wordpad_format_checks(const SuiteContext *context)
{
    static const AppCheck wordpad_checks[] = {
        {"wordpad_started", APP_WORDPAD_STARTED},     {"format_styles", APP_WORDPAD_FORMAT_STYLES},
        {"format_indent", APP_WORDPAD_FORMAT_INDENT}, {"format_tab", APP_WORDPAD_FORMAT_TAB},
        {"format_bullet", APP_WORDPAD_FORMAT_BULLET}, {"wordpad_closed", APP_WORDPAD_CLOSED},
    };

    run_volume_checks(context, wordpad_checks, sizeof(wordpad_checks) / sizeof(wordpad_checks[0]),
                      2, false);
}

/* WordPad's Edit menu: Copy, whose picture is a metafile of text (ADR-257), Paste, Find, Replace.
 */
static void run_gui_wordpad_edit_checks(const SuiteContext *context)
{
    static const AppCheck wordpad_checks[] = {
        {"wordpad_started", APP_WORDPAD_STARTED},     {"edit_copied", APP_WORDPAD_EDIT_COPIED},
        {"edit_pasted", APP_WORDPAD_EDIT_PASTED},     {"edit_found", APP_WORDPAD_EDIT_FOUND},
        {"edit_replaced", APP_WORDPAD_EDIT_REPLACED}, {"edit_cut", APP_WORDPAD_EDIT_CUT},
        {"wordpad_closed", APP_WORDPAD_CLOSED},
    };

    run_volume_checks(context, wordpad_checks, sizeof(wordpad_checks) / sizeof(wordpad_checks[0]),
                      2, false);
}

/* A word dragged within WordPad by OLE's DoDragDrop to RichEdit's own drop target (ADR-258). */
static void run_gui_wordpad_drag_checks(const SuiteContext *context)
{
    static const AppCheck wordpad_checks[] = {
        {"wordpad_started", APP_WORDPAD_STARTED},
        {"drag_selected", APP_WORDPAD_DRAG_SELECTED},
        {"drag_moved", APP_WORDPAD_DRAG_MOVED},
        {"wordpad_closed", APP_WORDPAD_CLOSED},
    };

    run_volume_checks(context, wordpad_checks, sizeof(wordpad_checks) / sizeof(wordpad_checks[0]),
                      2, false);
}

/* Windows 95's OLEDLG's Paste Special in WordPad, its formats listed, cancelled (ADR-256). */
static void run_gui_wordpad_paste_checks(const SuiteContext *context)
{
    static const AppCheck wordpad_checks[] = {
        {"wordpad_started", APP_WORDPAD_STARTED},
        {"paste_listed", APP_WORDPAD_PASTE_LISTED},
        {"paste_cancelled", APP_WORDPAD_PASTE_CANCELLED},
        {"wordpad_closed", APP_WORDPAD_CLOSED},
    };

    run_volume_checks(context, wordpad_checks, sizeof(wordpad_checks) / sizeof(wordpad_checks[0]),
                      2, false);
}

/* WordPad's boxes that only answer, and Exit's prompt (ADR-256). */
static void run_gui_wordpad_boxes_checks(const SuiteContext *context)
{
    static const AppCheck wordpad_checks[] = {
        {"wordpad_started", APP_WORDPAD_STARTED},
        {"boxes_page_setup", APP_WORDPAD_BOXES_PAGE_SETUP},
        {"boxes_print", APP_WORDPAD_BOXES_PRINT},
        {"boxes_options", APP_WORDPAD_BOXES_OPTIONS},
        {"boxes_insert_object", APP_WORDPAD_BOXES_INSERT_OBJECT},
        {"boxes_about_help", APP_WORDPAD_BOXES_ABOUT_HELP},
        {"boxes_exit", APP_WORDPAD_BOXES_EXIT},
        {"wordpad_closed", APP_WORDPAD_CLOSED},
    };

    run_volume_checks(context, wordpad_checks, sizeof(wordpad_checks) / sizeof(wordpad_checks[0]),
                      2, false);
}

/* WordPad's format bar's TrueType stand-ins, and one entered there and saved (ADR-256). */
static void run_gui_wordpad_fonts_checks(const SuiteContext *context)
{
    static const AppCheck wordpad_checks[] = {
        {"wordpad_started", APP_WORDPAD_STARTED},
        {"fonts_listed", APP_WORDPAD_FONTS_LISTED},
        {"fonts_saved", APP_WORDPAD_FONTS_SAVED},
        {"wordpad_closed", APP_WORDPAD_CLOSED},
    };

    run_volume_checks(context, wordpad_checks, sizeof(wordpad_checks) / sizeof(wordpad_checks[0]),
                      2, false);
}

/* Windows 95's Paint started from C: and closed again (ADR-251). */
static void run_gui_mspaint_start_checks(const SuiteContext *context)
{
    static const AppCheck mspaint_checks[] = {
        {"mspaint_started", APP_MSPAINT_STARTED},
        {"mspaint_untitled", APP_MSPAINT_UNTITLED},
        {"mspaint_closed", APP_MSPAINT_CLOSED},
    };

    run_volume_checks(context, mspaint_checks, sizeof(mspaint_checks) / sizeof(mspaint_checks[0]),
                      2, false);
}

/* Paint's tools drawn with the mouse, and their pixels in the picture saved (ADR-251). */
static void run_gui_mspaint_tools_checks(const SuiteContext *context)
{
    static const AppCheck mspaint_checks[] = {
        {"mspaint_started", APP_MSPAINT_USE_STARTED},
        {"tools_saved", APP_MSPAINT_TOOLS_SAVED},
        {"tools_pencil", APP_MSPAINT_TOOLS_PENCIL},
        {"tools_line", APP_MSPAINT_TOOLS_LINE},
        {"tools_rectangle", APP_MSPAINT_TOOLS_RECTANGLE},
        {"tools_ellipse", APP_MSPAINT_TOOLS_ELLIPSE},
        {"tools_fill", APP_MSPAINT_TOOLS_FILL},
        {"tools_fill_around", APP_MSPAINT_TOOLS_FILL_AROUND},
        {"mspaint_closed", APP_MSPAINT_USE_CLOSED},
        {"mspaint_waits", APP_MSPAINT_USE_WAITED},
    };

    run_volume_checks(context, mspaint_checks, sizeof(mspaint_checks) / sizeof(mspaint_checks[0]),
                      2, false);
}

/* Paint's pictures saved, opened, changed and saved again on C: (ADR-251). */
static void run_gui_mspaint_files_checks(const SuiteContext *context)
{
    static const AppCheck mspaint_checks[] = {
        {"mspaint_started", APP_MSPAINT_USE_STARTED}, {"files_saved", APP_MSPAINT_FILES_SAVED},
        {"files_new", APP_MSPAINT_FILES_NEW},         {"files_opened", APP_MSPAINT_FILES_OPENED},
        {"files_resaved", APP_MSPAINT_FILES_RESAVED}, {"mspaint_closed", APP_MSPAINT_USE_CLOSED},
        {"mspaint_waits", APP_MSPAINT_USE_WAITED},
    };

    run_volume_checks(context, mspaint_checks, sizeof(mspaint_checks) / sizeof(mspaint_checks[0]),
                      2, false);
}

/* Paint's Edit and Image menus, Edit Colors and Zoom, through OLE where Paint goes (ADR-251). */
static void run_gui_mspaint_edit_checks(const SuiteContext *context)
{
    static const AppCheck mspaint_checks[] = {
        {"mspaint_started", APP_MSPAINT_USE_STARTED},
        {"edit_copied", APP_MSPAINT_EDIT_COPIED},
        {"edit_pasted", APP_MSPAINT_EDIT_PASTED},
        {"edit_undone", APP_MSPAINT_EDIT_UNDONE},
        {"edit_inverted", APP_MSPAINT_EDIT_INVERTED},
        {"edit_flipped", APP_MSPAINT_EDIT_FLIPPED},
        {"edit_stretched", APP_MSPAINT_EDIT_STRETCHED},
        {"edit_attributes", APP_MSPAINT_EDIT_ATTRIBUTES},
        {"edit_colors", APP_MSPAINT_EDIT_COLORS},
        {"edit_zoomed", APP_MSPAINT_EDIT_ZOOMED},
        {"edit_undone_saved", APP_MSPAINT_EDIT_UNDONE_SAVED},
        {"mspaint_closed", APP_MSPAINT_USE_CLOSED},
        {"mspaint_waits", APP_MSPAINT_USE_WAITED},
    };

    run_volume_checks(context, mspaint_checks, sizeof(mspaint_checks) / sizeof(mspaint_checks[0]),
                      2, false);
}

static void run_gui_mspaint_formats_checks(const SuiteContext *context)
{
    static const AppCheck mspaint_checks[] = {
        {"mspaint_started", APP_MSPAINT_USE_STARTED},
        {"formats_24", APP_MSPAINT_FORMATS_24},
        {"formats_256", APP_MSPAINT_FORMATS_256},
        {"formats_16", APP_MSPAINT_FORMATS_16},
        {"formats_mono", APP_MSPAINT_FORMATS_MONO},
        {"formats_kept", APP_MSPAINT_FORMATS_KEPT},
        {"formats_opened", APP_MSPAINT_FORMATS_OPENED},
        {"formats_palette", APP_MSPAINT_FORMATS_PALETTE},
        {"mspaint_closed", APP_MSPAINT_USE_CLOSED},
        {"mspaint_waits", APP_MSPAINT_USE_WAITED},
    };

    run_volume_checks(context, mspaint_checks, sizeof(mspaint_checks) / sizeof(mspaint_checks[0]),
                      2, false);
}

static void run_gui_mspaint_view_checks(const SuiteContext *context)
{
    static const AppCheck mspaint_checks[] = {
        {"mspaint_started", APP_MSPAINT_USE_STARTED},
        {"view_colors", APP_MSPAINT_VIEW_COLORS},
        {"view_bars", APP_MSPAINT_VIEW_BARS},
        {"view_thumbnail", APP_MSPAINT_VIEW_THUMBNAIL},
        {"view_bitmap", APP_MSPAINT_VIEW_BITMAP},
        {"view_zoom", APP_MSPAINT_VIEW_ZOOM},
        {"mspaint_closed", APP_MSPAINT_USE_CLOSED},
        {"mspaint_waits", APP_MSPAINT_USE_WAITED},
    };

    run_volume_checks(context, mspaint_checks, sizeof(mspaint_checks) / sizeof(mspaint_checks[0]),
                      2, false);
}

static void run_gui_mspaint_big_checks(const SuiteContext *context)
{
    static const AppCheck mspaint_checks[] = {
        {"mspaint_started", APP_MSPAINT_USE_STARTED},
        {"big_copied", APP_MSPAINT_BIG_COPIED},
        {"mspaint_closed", APP_MSPAINT_USE_CLOSED},
        {"mspaint_waits", APP_MSPAINT_USE_WAITED},
    };

    run_volume_checks(context, mspaint_checks, sizeof(mspaint_checks) / sizeof(mspaint_checks[0]),
                      2, false);
}

static void run_gui_mspaint_spray_checks(const SuiteContext *context)
{
    static const AppCheck mspaint_checks[] = {
        {"mspaint_started", APP_MSPAINT_USE_STARTED},
        {"spray_airbrush", APP_MSPAINT_SPRAY_AIRBRUSH},
        {"spray_erased", APP_MSPAINT_SPRAY_ERASED},
        {"spray_color_erased", APP_MSPAINT_SPRAY_COLOR_ERASED},
        {"spray_picked", APP_MSPAINT_SPRAY_PICKED},
        {"mspaint_closed", APP_MSPAINT_USE_CLOSED},
        {"mspaint_waits", APP_MSPAINT_USE_WAITED},
    };

    run_volume_checks(context, mspaint_checks, sizeof(mspaint_checks) / sizeof(mspaint_checks[0]),
                      2, false);
}

static void run_gui_mspaint_text_checks(const SuiteContext *context)
{
    static const AppCheck mspaint_checks[] = {
        {"mspaint_started", APP_MSPAINT_USE_STARTED},
        {"text_fonts", APP_MSPAINT_TEXT_FONTS},
        {"text_opaque", APP_MSPAINT_TEXT_OPAQUE},
        {"text_transparent", APP_MSPAINT_TEXT_TRANSPARENT},
        {"mspaint_closed", APP_MSPAINT_USE_CLOSED},
        {"mspaint_waits", APP_MSPAINT_USE_WAITED},
    };

    run_volume_checks(context, mspaint_checks, sizeof(mspaint_checks) / sizeof(mspaint_checks[0]),
                      2, false);
}

static void run_gui_mspaint_shapes_checks(const SuiteContext *context)
{
    static const AppCheck mspaint_checks[] = {
        {"mspaint_started", APP_MSPAINT_USE_STARTED},
        {"shapes_curve", APP_MSPAINT_SHAPES_CURVE},
        {"shapes_polygon", APP_MSPAINT_SHAPES_POLYGON},
        {"shapes_rounded", APP_MSPAINT_SHAPES_ROUNDED},
        {"shapes_brush", APP_MSPAINT_SHAPES_BRUSH},
        {"shapes_wide", APP_MSPAINT_SHAPES_WIDE},
        {"shapes_right", APP_MSPAINT_SHAPES_RIGHT},
        {"shapes_filled", APP_MSPAINT_SHAPES_FILLED},
        {"mspaint_closed", APP_MSPAINT_USE_CLOSED},
        {"mspaint_waits", APP_MSPAINT_USE_WAITED},
    };

    run_volume_checks(context, mspaint_checks, sizeof(mspaint_checks) / sizeof(mspaint_checks[0]),
                      2, false);
}

static void run_gui_mspaint_select_checks(const SuiteContext *context)
{
    static const AppCheck mspaint_checks[] = {
        {"mspaint_started", APP_MSPAINT_USE_STARTED},
        {"select_moved", APP_MSPAINT_SELECT_MOVED},
        {"select_copied", APP_MSPAINT_SELECT_COPIED},
        {"select_cleared", APP_MSPAINT_SELECT_CLEARED},
        {"select_cut", APP_MSPAINT_SELECT_CUT},
        {"select_copy_to", APP_MSPAINT_SELECT_COPY_TO},
        {"select_pasted", APP_MSPAINT_SELECT_PASTED},
        {"mspaint_closed", APP_MSPAINT_USE_CLOSED},
        {"mspaint_waits", APP_MSPAINT_USE_WAITED},
    };

    run_volume_checks(context, mspaint_checks, sizeof(mspaint_checks) / sizeof(mspaint_checks[0]),
                      2, false);
}

static void run_gui_mspaint_image_checks(const SuiteContext *context)
{
    static const AppCheck mspaint_checks[] = {
        {"mspaint_started", APP_MSPAINT_USE_STARTED},
        {"image_rotated", APP_MSPAINT_IMAGE_ROTATED},
        {"image_skewed", APP_MSPAINT_IMAGE_SKEWED},
        {"image_inverted", APP_MSPAINT_IMAGE_INVERTED},
        {"image_undone", APP_MSPAINT_IMAGE_UNDONE},
        {"image_cleared", APP_MSPAINT_IMAGE_CLEARED},
        {"image_black_white", APP_MSPAINT_IMAGE_BLACK_WHITE},
        {"mspaint_closed", APP_MSPAINT_USE_CLOSED},
        {"mspaint_waits", APP_MSPAINT_USE_WAITED},
    };

    run_volume_checks(context, mspaint_checks, sizeof(mspaint_checks) / sizeof(mspaint_checks[0]),
                      2, false);
}

static void run_gui_mspaint_boxes_checks(const SuiteContext *context)
{
    static const AppCheck mspaint_checks[] = {
        {"mspaint_started", APP_MSPAINT_USE_STARTED},
        {"boxes_print", APP_MSPAINT_BOXES_PRINT},
        {"boxes_page_setup", APP_MSPAINT_BOXES_PAGE_SETUP},
        {"boxes_preview", APP_MSPAINT_BOXES_PREVIEW},
        {"boxes_help", APP_MSPAINT_BOXES_HELP},
        {"boxes_about", APP_MSPAINT_BOXES_ABOUT},
        {"boxes_wallpaper", APP_MSPAINT_BOXES_WALLPAPER},
        {"mspaint_closed", APP_MSPAINT_USE_CLOSED},
        {"mspaint_waits", APP_MSPAINT_USE_WAITED},
    };

    run_volume_checks(context, mspaint_checks, sizeof(mspaint_checks) / sizeof(mspaint_checks[0]),
                      2, false);
}

static void run_gui_mspaint_wallpaper_checks(const SuiteContext *context)
{
    static const AppCheck mspaint_checks[] = {
        {"mspaint_started", APP_MSPAINT_USE_STARTED},
        {"wallpaper_tiled", APP_MSPAINT_WALLPAPER_TILED},
        {"wallpaper_kept", APP_MSPAINT_WALLPAPER_KEPT},
        {"wallpaper_centred", APP_MSPAINT_WALLPAPER_CENTRED},
        {"mspaint_closed", APP_MSPAINT_USE_CLOSED},
        {"mspaint_waits", APP_MSPAINT_USE_WAITED},
    };

    run_volume_checks(context, mspaint_checks, sizeof(mspaint_checks) / sizeof(mspaint_checks[0]),
                      2, false);
}

/* On the shell's disk, whose list is a text document to open (ADR-190). */
static void run_gui_shell_execute_checks(const SuiteContext *context)
{
    static const AppCheck shell_execute_checks[] = {
        {"shellexec_program", APP_SHELLEXEC_PROGRAM},
        {"shellexec_document", APP_SHELLEXEC_DOCUMENT},
        {"shellexec_refused", APP_SHELLEXEC_REFUSED},
        {"shellexec_quoted", APP_SHELLEXEC_QUOTED},
        {"shellexec_no_directory", APP_SHELLEXEC_NO_DIRECTORY},
        {"shellexec_errors", APP_SHELLEXEC_ERRORS},
        {"shellexec_bare", APP_SHELLEXEC_BARE},
        {"shellexec_apart", APP_SHELLEXEC_APART},
        {"shellexec_shortcut", APP_SHELLEXEC_SHORTCUT},
    };

    run_volume_checks(context, shell_execute_checks,
                      sizeof(shell_execute_checks) / sizeof(shell_execute_checks[0]), 2, false);
}

static void run_system_ordinals_checks(const SuiteContext *context)
{
    static const AppCheck ordinals_checks[] = {
        {"system_ordinals_bound", APP_SYSORD_BOUND},
        {"system_ordinals_called", APP_SYSORD_CALLED},
        {"system_ordinals_by_ordinal", APP_SYSORD_BY_ORDINAL},
        {"system_ordinals_misses", APP_SYSORD_MISSES},
        {"system_ordinals_aliases", APP_SYSORD_ALIASES},
        {"system_ordinals_stack_balance", APP_SYSORD_STACK_BALANCE},
    };

    run_self_checking_application(context, ordinals_checks,
                                  sizeof(ordinals_checks) / sizeof(ordinals_checks[0]));
}

static void run_send_threads_checks(const SuiteContext *context)
{
    static const AppCheck send_checks[] = {
        {"send_idle", APP_SEND_IDLE},
        {"send_timeout_idle", APP_SEND_TIMEOUT_IDLE},
        {"send_null_result", APP_SEND_NULL_RESULT},
        {"send_busy", APP_SEND_BUSY},
        {"send_crossed", APP_SEND_CROSSED},
        {"send_block", APP_SEND_BLOCK},
        {"send_ended", APP_SEND_ENDED},
        {"send_dead", APP_SEND_DEAD},
        {"send_stack_balance", APP_SEND_STACK_BALANCE},
        {"send_nested", APP_SEND_NESTED},
    };

    run_self_checking_application(context, send_checks,
                                  sizeof(send_checks) / sizeof(send_checks[0]));
}

static void run_broadcast_checks(const SuiteContext *context)
{
    static const AppCheck broadcast_checks[] = {
        {"broadcast_send_all", APP_BROADCAST_SEND_ALL},
        {"broadcast_send_order", APP_BROADCAST_SEND_ORDER},
        {"broadcast_send_answer", APP_BROADCAST_SEND_ANSWER},
        {"broadcast_other_thread", APP_BROADCAST_OTHER_THREAD},
        {"broadcast_post_owned", APP_BROADCAST_POST_OWNED},
        {"broadcast_timeout", APP_BROADCAST_TIMEOUT},
        {"broadcast_notify", APP_BROADCAST_NOTIFY},
        {"broadcast_all_ones", APP_BROADCAST_ALL_ONES},
    };

    run_self_checking_application(context, broadcast_checks,
                                  sizeof(broadcast_checks) / sizeof(broadcast_checks[0]));
}

static void run_msgwait_send_checks(const SuiteContext *context)
{
    static const AppCheck send_checks[] = {
        {"msgwait_send_at_once", APP_MSGWAIT_SEND_AT_ONCE},
        {"msgwait_send_event", APP_MSGWAIT_SEND_EVENT},
        {"msgwait_held", APP_MSGWAIT_HELD},
    };

    run_self_checking_application(context, send_checks,
                                  sizeof(send_checks) / sizeof(send_checks[0]));
}

static void run_thread_queues_checks(const SuiteContext *context)
{
    static const AppCheck queue_checks[] = {
        {"thread_queues_in_turn", APP_THREAD_QUEUES_IN_TURN},
        {"thread_queues_left", APP_THREAD_QUEUES_LEFT},
        {"thread_queues_uncovered", APP_THREAD_QUEUES_UNCOVERED},
        {"thread_queues_told", APP_THREAD_QUEUES_TOLD},
        {"thread_queues_active", APP_THREAD_QUEUES_ACTIVE},
    };

    run_self_checking_application(context, queue_checks,
                                  sizeof(queue_checks) / sizeof(queue_checks[0]));
}

static void run_default_place_checks(const SuiteContext *context)
{
    static const AppCheck place_checks[] = {
        {"default_place_places", APP_DEFAULT_PLACE_PLACES},
        {"default_place_box", APP_DEFAULT_PLACE_BOX},
        {"default_place_dialog", APP_DEFAULT_PLACE_DIALOG},
    };

    run_self_checking_application(context, place_checks,
                                  sizeof(place_checks) / sizeof(place_checks[0]));
}

static void run_own_frame_checks(const SuiteContext *context)
{
    static const AppCheck frame_checks[] = {
        {"own_frame_made", APP_OWN_FRAME_MADE},
        {"own_frame_child", APP_OWN_FRAME_CHILD},
        {"own_frame_moved", APP_OWN_FRAME_MOVED},
        {"own_frame_painted", APP_OWN_FRAME_PAINTED},
        {"own_frame_whole", APP_OWN_FRAME_WHOLE},
        {"own_frame_whole_hit", APP_OWN_FRAME_WHOLE_HIT},
        {"own_frame_whole_painted", APP_OWN_FRAME_WHOLE_PAINTED},
        {"own_frame_whole_reframed", APP_OWN_FRAME_WHOLE_REFRAMED},
        {"own_frame_whole_later", APP_OWN_FRAME_WHOLE_LATER},
        {"own_frame_whole_opened", APP_OWN_FRAME_WHOLE_OPENED},
        {"own_frame_past", APP_OWN_FRAME_PAST},
    };

    run_self_checking_application(context, frame_checks,
                                  sizeof(frame_checks) / sizeof(frame_checks[0]));
}

static void run_saved_bits_stale_checks(const SuiteContext *context)
{
    static const AppCheck stale_checks[] = {
        {"saved_bits_stale_shown", APP_SAVED_BITS_STALE_SHOWN},
        {"saved_bits_stale_owed", APP_SAVED_BITS_STALE_OWED},
        {"saved_bits_stale_kept", APP_SAVED_BITS_STALE_KEPT},
        {"saved_bits_stale_painted", APP_SAVED_BITS_STALE_PAINTED},
        {"saved_bits_stale_erased", APP_SAVED_BITS_STALE_ERASED},
        {"saved_bits_stale_frame", APP_SAVED_BITS_STALE_FRAME},
        {"saved_bits_stale_desktop", APP_SAVED_BITS_STALE_DESKTOP},
        {"saved_bits_stale_swp", APP_SAVED_BITS_STALE_SWP},
        {"saved_bits_stale_swp_hide", APP_SAVED_BITS_STALE_SWP_HIDE},
        {"saved_bits_stale_getdc", APP_SAVED_BITS_STALE_GETDC},
        {"saved_bits_stale_moved", APP_SAVED_BITS_STALE_MOVED},
        {"saved_bits_stale_above", APP_SAVED_BITS_STALE_ABOVE},
        {"saved_bits_stale_carried", APP_SAVED_BITS_STALE_CARRIED},
        {"saved_bits_stale_reversed", APP_SAVED_BITS_STALE_REVERSED},
    };

    run_self_checking_application(context, stale_checks,
                                  sizeof(stale_checks) / sizeof(stale_checks[0]));
}

static void run_find_window_ex_checks(const SuiteContext *context)
{
    static const AppCheck find_checks[] = {
        {"find_window_ex_top", APP_FIND_WINDOW_EX_TOP},
        {"find_window_ex_children", APP_FIND_WINDOW_EX_CHILDREN},
        {"find_window_ex_none", APP_FIND_WINDOW_EX_NONE},
    };

    run_self_checking_application(context, find_checks,
                                  sizeof(find_checks) / sizeof(find_checks[0]));
}

static void run_shell_folders_checks(const SuiteContext *context)
{
    static const AppCheck folder_checks[] = {
        {"shell_folders_sent", APP_SHELL_FOLDERS_SENT},
        {"shell_folders_refused", APP_SHELL_FOLDERS_REFUSED},
        {"shell_folders_change_path", APP_SHELL_FOLDERS_CHANGE_PATH},
        {"shell_folders_change_list", APP_SHELL_FOLDERS_CHANGE_LIST},
        {"shell_folders_bin", APP_SHELL_FOLDERS_BIN},
        {"shell_folders_lists", APP_SHELL_FOLDERS_LISTS},
    };

    run_volume_checks(context, folder_checks, sizeof(folder_checks) / sizeof(folder_checks[0]), 2,
                      false);
}

static void run_file_box_checks(const SuiteContext *context)
{
    static const AppCheck file_box_checks[] = {
        {"file_box_pattern", APP_GUI_FILE_BOX_PATTERN},
        {"file_box_folder", APP_GUI_FILE_BOX_FOLDER},
        {"file_box_extension", APP_GUI_FILE_BOX_EXTENSION},
        {"file_box_icons", APP_GUI_FILE_BOX_ICONS},
        {"file_box_new", APP_GUI_FILE_BOX_NEW},
        {"file_box_old_save", APP_GUI_FILE_BOX_OLD_SAVE},
    };

    run_volume_checks(context, file_box_checks,
                      sizeof(file_box_checks) / sizeof(file_box_checks[0]), 2, false);
}

static void run_link_icon_checks(const SuiteContext *context)
{
    static const AppCheck link_icon_checks[] = {
        {"shell_link_icon_picture", APP_SHELL_LINK_ICON_PICTURE},
        {"shell_link_icon_flag", APP_SHELL_LINK_ICON_FLAG},
        {"shell_link_icon_target", APP_SHELL_LINK_ICON_TARGET},
    };

    run_volume_checks(context, link_icon_checks,
                      sizeof(link_icon_checks) / sizeof(link_icon_checks[0]), 2, false);
}

static void run_bin_verbs_checks(const SuiteContext *context)
{
    static const AppCheck bin_checks[] = {
        {"bin_verbs_list", APP_BIN_VERBS_LIST},
        {"bin_verbs_restore", APP_BIN_VERBS_RESTORE},
        {"bin_verbs_delete", APP_BIN_VERBS_DELETE},
        {"bin_verbs_empty", APP_BIN_VERBS_EMPTY},
        {"bin_verbs_kept_empty", APP_BIN_VERBS_KEPT_EMPTY},
        {"bin_verbs_refused", APP_BIN_VERBS_REFUSED},
        {"bin_verbs_one", APP_BIN_VERBS_ONE},
        {"bin_verbs_replace_box", APP_BIN_VERBS_REPLACE_BOX},
        {"bin_verbs_read_only", APP_BIN_VERBS_READ_ONLY},
        {"bin_verbs_special_box", APP_BIN_VERBS_SPECIAL_BOX},
        {"bin_verbs_replace_held", APP_BIN_VERBS_REPLACE_HELD},
    };

    run_volume_checks(context, bin_checks, sizeof(bin_checks) / sizeof(bin_checks[0]), 2, false);
}

static void run_full_screen_checks(const SuiteContext *context)
{
    static const AppCheck screen_checks[] = {
        {"full_screen_topmost", APP_FULL_SCREEN_TOPMOST},
        {"full_screen_under", APP_FULL_SCREEN_UNDER},
        {"full_screen_back", APP_FULL_SCREEN_BACK},
        {"full_screen_menued", APP_FULL_SCREEN_MENUED},
        {"full_screen_over_desktop", APP_FULL_SCREEN_OVER_DESKTOP},
        {"full_screen_button", APP_FULL_SCREEN_BUTTON},
        {"full_screen_covered", APP_FULL_SCREEN_COVERED},
    };

    run_volume_checks(context, screen_checks, sizeof(screen_checks) / sizeof(screen_checks[0]), 2,
                      false);
}

static void run_copy_self_checks(const SuiteContext *context)
{
    static const AppCheck copy_checks[] = {
        {"copy_self_renamed", APP_COPY_SELF_RENAMED},
        {"copy_self_refused", APP_COPY_SELF_REFUSED},
        {"copy_self_numbered", APP_COPY_SELF_NUMBERED},
    };

    run_volume_checks(context, copy_checks, sizeof(copy_checks) / sizeof(copy_checks[0]), 2, false);
}

static void run_app_paths_checks(const SuiteContext *context)
{
    static const AppCheck app_paths_checks[] = {
        {"app_paths_exe", APP_APPPATHS_EXE},           {"app_paths_bare", APP_APPPATHS_BARE},
        {"app_paths_path", APP_APPPATHS_PATH},         {"app_paths_gone", APP_APPPATHS_GONE},
        {"app_paths_defaults", APP_APPPATHS_DEFAULTS},
    };

    run_volume_checks(context, app_paths_checks,
                      sizeof(app_paths_checks) / sizeof(app_paths_checks[0]), 2, false);
}

static void run_folder_open_checks(const SuiteContext *context)
{
    static const AppCheck open_checks[] = {
        {"folder_open_one", APP_FOLDER_OPEN_ONE},
        {"folder_open_sizes", APP_FOLDER_OPEN_SIZES},
        {"folder_open_spellings", APP_FOLDER_OPEN_SPELLINGS},
        {"folder_open_restored", APP_FOLDER_OPEN_RESTORED},
        {"folder_open_parent", APP_FOLDER_OPEN_PARENT},
        {"folder_open_closed", APP_FOLDER_OPEN_CLOSED},
        {"folder_open_focus", APP_FOLDER_OPEN_FOCUS},
        {"folder_open_later", APP_FOLDER_OPEN_LATER},
    };

    run_volume_checks(context, open_checks, sizeof(open_checks) / sizeof(open_checks[0]), 2, false);
}

static void run_folder_views_checks(const SuiteContext *context)
{
    static const AppCheck views_checks[] = {
        {"folder_views_columns", APP_FOLDER_VIEWS_COLUMNS},
        {"folder_views_texts", APP_FOLDER_VIEWS_TEXTS},
        {"folder_views_sorted", APP_FOLDER_VIEWS_SORTED},
        {"folder_views_arranged", APP_FOLDER_VIEWS_ARRANGED},
        {"folder_views_modes", APP_FOLDER_VIEWS_MODES},
        {"folder_views_status", APP_FOLDER_VIEWS_STATUS},
        {"folder_views_refresh", APP_FOLDER_VIEWS_REFRESH},
        {"folder_views_drives", APP_FOLDER_VIEWS_DRIVES},
        {"folder_views_styles", APP_FOLDER_VIEWS_STYLES},
        {"folder_views_wheel", APP_FOLDER_VIEWS_WHEEL},
    };

    run_volume_checks(context, views_checks, sizeof(views_checks) / sizeof(views_checks[0]), 2,
                      false);
}

static void run_folder_streams_checks(const SuiteContext *context)
{
    static const AppCheck streams_checks[] = {
        {"folder_streams_kept", APP_FOLDER_STREAMS_KEPT},
        {"folder_streams_columns", APP_FOLDER_STREAMS_COLUMNS},
        {"folder_streams_again", APP_FOLDER_STREAMS_AGAIN},
        {"folder_streams_new", APP_FOLDER_STREAMS_NEW},
        {"folder_streams_cap", APP_FOLDER_STREAMS_CAP},
        {"folder_streams_bars_first", APP_FOLDER_STREAMS_BARS_FIRST},
    };

    run_volume_checks(context, streams_checks, sizeof(streams_checks) / sizeof(streams_checks[0]),
                      2, false);
}

static void run_folder_bars_checks(const SuiteContext *context)
{
    static const AppCheck bars_checks[] = {
        {"folder_bars_toolbar", APP_FOLDER_BARS_TOOLBAR},
        {"folder_bars_views", APP_FOLDER_BARS_VIEWS},
        {"folder_bars_tip", APP_FOLDER_BARS_TIP},
        {"folder_bars_address", APP_FOLDER_BARS_ADDRESS},
        {"folder_bars_pick", APP_FOLDER_BARS_PICK},
        {"folder_bars_menus", APP_FOLDER_BARS_MENUS},
        {"folder_bars_help", APP_FOLDER_BARS_HELP},
        {"folder_bars_kept", APP_FOLDER_BARS_KEPT},
        {"folder_bars_tree", APP_FOLDER_BARS_TREE},
        {"folder_bars_address_tip", APP_FOLDER_BARS_ADDRESS_TIP},
        {"folder_bars_verb_help", APP_FOLDER_BARS_VERB_HELP},
        {"folder_bars_about", APP_FOLDER_BARS_ABOUT},
    };

    run_volume_checks(context, bars_checks, sizeof(bars_checks) / sizeof(bars_checks[0]), 2, false);
}

static void run_folder_files_checks(const SuiteContext *context)
{
    static const AppCheck files_checks[] = {
        {"folder_files_renamed", APP_FOLDER_FILES_RENAMED},
        {"folder_files_refused", APP_FOLDER_FILES_REFUSED},
        {"folder_files_new", APP_FOLDER_FILES_NEW},
        {"folder_files_deleted", APP_FOLDER_FILES_DELETED},
        {"folder_files_for_good", APP_FOLDER_FILES_FOR_GOOD},
        {"folder_files_select_all", APP_FOLDER_FILES_SELECT_ALL},
        {"folder_files_inverted", APP_FOLDER_FILES_INVERTED},
        {"folder_files_case", APP_FOLDER_FILES_CASE},
        {"folder_files_numbered", APP_FOLDER_FILES_NUMBERED},
        {"folder_files_focused_first", APP_FOLDER_FILES_FOCUSED_FIRST},
        {"folder_files_foreground", APP_FOLDER_FILES_FOREGROUND},
        {"folder_files_retyped", APP_FOLDER_FILES_RETYPED},
    };

    run_volume_checks(context, files_checks, sizeof(files_checks) / sizeof(files_checks[0]), 2,
                      false);
}

static void run_folder_refresh_checks(const SuiteContext *context)
{
    static const AppCheck refresh_checks[] = {
        {"folder_refresh_names", APP_FOLDER_REFRESH_NAMES},
        {"folder_refresh_keyed", APP_FOLDER_REFRESH_KEYED},
        {"folder_refresh_notified", APP_FOLDER_REFRESH_NOTIFIED},
        {"folder_refresh_folder_gone", APP_FOLDER_REFRESH_FOLDER_GONE},
        {"folder_refresh_desktop", APP_FOLDER_REFRESH_DESKTOP},
        {"folder_refresh_prompt", APP_FOLDER_REFRESH_PROMPT},
    };

    run_volume_checks(context, refresh_checks, sizeof(refresh_checks) / sizeof(refresh_checks[0]),
                      2, false);
}

static void run_recycle_window_checks(const SuiteContext *context)
{
    static const AppCheck bin_checks[] = {
        {"recycle_window_opened", APP_RECYCLE_WINDOW_OPENED},
        {"recycle_window_listed", APP_RECYCLE_WINDOW_LISTED},
        {"recycle_window_desktop", APP_RECYCLE_WINDOW_DESKTOP},
        {"recycle_window_restored", APP_RECYCLE_WINDOW_RESTORED},
        {"recycle_window_deleted", APP_RECYCLE_WINDOW_DELETED},
        {"recycle_window_emptied", APP_RECYCLE_WINDOW_EMPTIED},
        {"recycle_window_followed", APP_RECYCLE_WINDOW_FOLLOWED},
    };

    run_volume_checks(context, bin_checks, sizeof(bin_checks) / sizeof(bin_checks[0]), 2, false);
}

static void run_progman_checks(const SuiteContext *context)
{
    static const AppCheck progman_checks[] = {
        {"progman_connected", APP_PROGMAN_CONNECTED}, {"progman_group", APP_PROGMAN_GROUP},
        {"progman_item", APP_PROGMAN_ITEM},           {"progman_requested", APP_PROGMAN_REQUESTED},
        {"progman_deleted", APP_PROGMAN_DELETED},     {"progman_quoted", APP_PROGMAN_QUOTED},
        {"progman_followed", APP_PROGMAN_FOLLOWED},
    };

    run_volume_checks(context, progman_checks, sizeof(progman_checks) / sizeof(progman_checks[0]),
                      2, false);
}

static void run_activation_checks(const SuiteContext *context)
{
    static const AppCheck activation_checks[] = {
        {"activation_destroy", APP_GUI_ACTIVATION_DESTROY},
        {"activation_hide", APP_GUI_ACTIVATION_HIDE},
        {"activation_minimize", APP_GUI_ACTIVATION_MINIMIZE},
        {"activation_disable", APP_GUI_ACTIVATION_DISABLE},
        {"activation_bottom", APP_GUI_ACTIVATION_BOTTOM},
        {"activation_last", APP_GUI_ACTIVATION_LAST},
        {"activation_fallback", APP_GUI_ACTIVATION_FALLBACK},
        {"activation_owner", APP_GUI_ACTIVATION_OWNER},
        {"activation_owned", APP_GUI_ACTIVATION_OWNED},
        {"activation_desktop", APP_GUI_ACTIVATION_DESKTOP},
        {"activation_drawn_after", APP_GUI_ACTIVATION_DRAWN_AFTER},
        {"activation_caption", APP_GUI_ACTIVATION_CAPTION},
        {"activation_bounced", APP_GUI_ACTIVATION_BOUNCED},
        {"activation_close_key", APP_GUI_ACTIVATION_CLOSE_KEY},
    };

    run_self_checking_application(context, activation_checks,
                                  sizeof(activation_checks) / sizeof(activation_checks[0]));
}

static void run_shell_hook_checks(const SuiteContext *context)
{
    static const AppCheck shell_hook_checks[] = {
        {"shell_hook_answers", APP_SHELL_HOOK_ANSWERS},
        {"shell_hook_quiet", APP_SHELL_HOOK_QUIET},
        {"shell_hook_told", APP_SHELL_HOOK_TOLD},
        {"shell_hook_silent", APP_SHELL_HOOK_SILENT},
        {"shell_hook_forgotten", APP_SHELL_HOOK_FORGOTTEN},
        {"shell_hook_under", APP_SHELL_HOOK_UNDER},
        {"shell_hook_owners", APP_SHELL_HOOK_OWNERS},
        {"shell_hook_icon", APP_SHELL_HOOK_ICON},
    };

    run_self_checking_application(context, shell_hook_checks,
                                  sizeof(shell_hook_checks) / sizeof(shell_hook_checks[0]));
}

static void run_desktop_checks(const SuiteContext *context)
{
    static const AppCheck desktop_checks[] = {
        {"desktop_progman", APP_DESKTOP_PROGMAN}, {"desktop_view", APP_DESKTOP_VIEW},
        {"desktop_items", APP_DESKTOP_ITEMS},     {"desktop_state", APP_DESKTOP_STATE},
        {"desktop_menus", APP_DESKTOP_MENUS},
    };

    run_self_checking_application(context, desktop_checks,
                                  sizeof(desktop_checks) / sizeof(desktop_checks[0]));
}

static void run_task_menu_checks(const SuiteContext *context)
{
    static const AppCheck task_menu_checks[] = {
        {"task_menu_placed", APP_TASK_MENU_PLACED},
        {"task_menu_default", APP_TASK_MENU_DEFAULT},
        {"task_menu_keyboard", APP_TASK_MENU_KEYBOARD},
    };

    run_self_checking_application(context, task_menu_checks,
                                  sizeof(task_menu_checks) / sizeof(task_menu_checks[0]));
}

static void run_button_picture_checks(const SuiteContext *context)
{
    static const AppCheck picture_checks[] = {
        {"button_picture_image", APP_BUTTON_PICTURE_IMAGE},
        {"button_picture_drawn", APP_BUTTON_PICTURE_DRAWN},
        {"button_picture_pushed", APP_BUTTON_PICTURE_PUSHED},
    };

    run_self_checking_application(context, picture_checks,
                                  sizeof(picture_checks) / sizeof(picture_checks[0]));
}

static void run_input_idle_checks(const SuiteContext *context)
{
    static const AppCheck idle_checks[] = {
        {"input_idle_waited", APP_INPUT_IDLE_WAITED},
        {"input_idle_bad_handle", APP_INPUT_IDLE_BAD_HANDLE},
        {"input_idle_key_scan", APP_INPUT_IDLE_KEY_SCAN},
    };

    run_self_checking_application(context, idle_checks,
                                  sizeof(idle_checks) / sizeof(idle_checks[0]));
}

static void run_switch_keys_checks(const SuiteContext *context)
{
    static const AppCheck switch_checks[] = {
        {"switch_box", APP_SWITCH_BOX},
        {"switch_tab", APP_SWITCH_TAB},
        {"switch_back", APP_SWITCH_BACK},
        {"switch_cancel", APP_SWITCH_CANCEL},
        {"switch_alt_escape", APP_SWITCH_ALT_ESCAPE},
        {"switch_control_escape", APP_SWITCH_CONTROL_ESCAPE},
        {"switch_step_back", APP_SWITCH_STEP_BACK},
        {"switch_lowered_uncovers", APP_SWITCH_LOWERED_UNCOVERS},
        {"switch_open_box", APP_SWITCH_OPEN_BOX},
        {"switch_hidden_box", APP_SWITCH_HIDDEN_BOX},
        {"switch_owner_icon", APP_SWITCH_OWNER_ICON},
        {"switch_disabled", APP_SWITCH_DISABLED},
        {"switch_from_unlisted", APP_SWITCH_FROM_UNLISTED},
        {"switch_tool_owner", APP_SWITCH_TOOL_OWNER},
        {"switch_hidden_owner", APP_SWITCH_HIDDEN_OWNER},
        {"switch_hidden_active", APP_SWITCH_HIDDEN_ACTIVE},
    };

    run_self_checking_application(context, switch_checks,
                                  sizeof(switch_checks) / sizeof(switch_checks[0]));
}

static void run_windows_key_checks(const SuiteContext *context)
{
    static const AppCheck key_checks[] = {
        {"windows_key_alone", APP_WINDOWS_KEY_ALONE},
        {"windows_key_held", APP_WINDOWS_KEY_HELD},
        {"windows_key_with", APP_WINDOWS_KEY_WITH},
        {"windows_key_after", APP_WINDOWS_KEY_AFTER},
        {"windows_key_hot", APP_WINDOWS_KEY_HOT},
        {"windows_key_switching", APP_WINDOWS_KEY_SWITCHING},
    };

    run_self_checking_application(context, key_checks, sizeof(key_checks) / sizeof(key_checks[0]));
}

static void run_windows_key_exclusive_checks(const SuiteContext *context)
{
    static const AppCheck key_checks[] = {
        {"windows_key_exclusive", APP_WINDOWS_KEY_EXCLUSIVE},
        {"windows_key_back", APP_WINDOWS_KEY_BACK},
    };

    run_self_checking_application(context, key_checks, sizeof(key_checks) / sizeof(key_checks[0]));
}

static void run_min_rect_checks(const SuiteContext *context)
{
    static const AppCheck min_rect_checks[] = {
        {"min_rect_sent", APP_MIN_RECT_SENT},
        {"min_rect_restore", APP_MIN_RECT_RESTORE},
        {"min_rect_zoom", APP_MIN_RECT_ZOOM},
        {"min_rect_syscommand", APP_MIN_RECT_SYSCOMMAND},
    };

    run_self_checking_application(context, min_rect_checks,
                                  sizeof(min_rect_checks) / sizeof(min_rect_checks[0]));
}

static void run_tray_protocol_checks(const SuiteContext *context)
{
    static const AppCheck tray_checks[] = {
        {"tray_absent", APP_TRAY_PROTOCOL_ABSENT},
        {"tray_notify_icon", APP_TRAY_PROTOCOL_NOTIFY},
        {"tray_appbar_rect", APP_TRAY_PROTOCOL_APPBAR},
        {"tray_appbar_bare", APP_TRAY_PROTOCOL_BARE},
        {"tray_appbar_refused", APP_TRAY_PROTOCOL_REFUSED},
    };

    run_self_checking_application(context, tray_checks,
                                  sizeof(tray_checks) / sizeof(tray_checks[0]));
}

static void run_copydata_checks(const SuiteContext *context)
{
    static const AppCheck copydata_checks[] = {
        {"copydata_read", APP_COPYDATA_READ},
        {"copydata_answered", APP_COPYDATA_ANSWERED},
    };

    run_self_checking_application(context, copydata_checks,
                                  sizeof(copydata_checks) / sizeof(copydata_checks[0]));
}

static void run_user_w95stubs_checks(const SuiteContext *context)
{
    static const AppCheck u32stubs_checks[] = {
        {"u32stubs_answers", APP_U32STUBS_ANSWERS},
        {"u32stubs_errors", APP_U32STUBS_ERRORS},
        {"u32stubs_unwritten", APP_U32STUBS_UNWRITTEN},
        {"u32stubs_stack_balance", APP_U32STUBS_STACK_BALANCE},
    };

    run_self_checking_application(context, u32stubs_checks,
                                  sizeof(u32stubs_checks) / sizeof(u32stubs_checks[0]));
}

static void run_palette_use_checks(const SuiteContext *context)
{
    static const AppCheck paluse_checks[] = {
        {"paluse_answers", APP_PALUSE_ANSWERS},
        {"paluse_error_kept", APP_PALUSE_ERROR_KEPT},
        {"paluse_stack_balance", APP_PALUSE_STACK_BALANCE},
    };

    run_self_checking_application(context, paluse_checks,
                                  sizeof(paluse_checks) / sizeof(paluse_checks[0]));
}

static void run_icon_files_checks(const SuiteContext *context)
{
    static const AppCheck iconfile_checks[] = {
        {"iconfile_written", APP_ICONFILE_WRITTEN},
        {"iconfile_cursor", APP_ICONFILE_CURSOR},
        {"iconfile_icon", APP_ICONFILE_ICON},
        {"iconfile_bitmap", APP_ICONFILE_BITMAP},
        {"iconfile_refused", APP_ICONFILE_REFUSED},
        {"iconfile_destroyed", APP_ICONFILE_DESTROYED},
        {"iconfile_stack_balance", APP_ICONFILE_STACK_BALANCE},
    };

    run_volume_checks(context, iconfile_checks,
                      sizeof(iconfile_checks) / sizeof(iconfile_checks[0]), 2, false);
}

static void run_cursor_gone_checks(const SuiteContext *context)
{
    static const AppCheck cursorgone_checks[] = {
        {"cursorgone_made", APP_CURSORGONE_MADE},
        {"cursorgone_clean", APP_CURSORGONE_CLEAN},
        {"cursorgone_caret", APP_CURSORGONE_CARET},
    };

    run_self_checking_application(context, cursorgone_checks,
                                  sizeof(cursorgone_checks) / sizeof(cursorgone_checks[0]));
}

static void run_suspend_send_checks(const SuiteContext *context)
{
    static const AppCheck suspendsend_checks[] = {
        {"suspendsend_held", APP_SUSPENDSEND_HELD},
        {"suspendsend_delivered", APP_SUSPENDSEND_DELIVERED},
        {"suspendsend_ended", APP_SUSPENDSEND_ENDED},
    };

    run_self_checking_application(context, suspendsend_checks,
                                  sizeof(suspendsend_checks) / sizeof(suspendsend_checks[0]));
}

static void run_carry_strings_checks(const SuiteContext *context)
{
    static const AppCheck carry_checks[] = {
        {"carry_list", APP_CARRY_LIST},       {"carry_data", APP_CARRY_DATA},
        {"carry_combo", APP_CARRY_COMBO},     {"carry_edit", APP_CARRY_EDIT},
        {"carry_section", APP_CARRY_SECTION}, {"carry_answers", APP_CARRY_ANSWERS},
        {"carry_long", APP_CARRY_LONG},       {"carry_gave_up", APP_CARRY_GAVE_UP},
    };

    run_self_checking_application(context, carry_checks,
                                  sizeof(carry_checks) / sizeof(carry_checks[0]));
}

static void run_dde_carry_checks(const SuiteContext *context)
{
    static const AppCheck dde_carry_checks[] = {
        {"dde_carry_executed", APP_DDE_CARRY_EXECUTED},   {"dde_carry_acked", APP_DDE_CARRY_ACKED},
        {"dde_carry_requested", APP_DDE_CARRY_REQUESTED}, {"dde_carry_long", APP_DDE_CARRY_LONG},
        {"dde_carry_freed", APP_DDE_CARRY_FREED},         {"dde_carry_twice", APP_DDE_CARRY_TWICE},
    };

    run_self_checking_application(context, dde_carry_checks,
                                  sizeof(dde_carry_checks) / sizeof(dde_carry_checks[0]));
}

static void run_metafile_play_checks(const SuiteContext *context)
{
    static const AppCheck metafile_play_checks[] = {
        {"metafile_play_lines", APP_GUI_METAFILE_PLAY_LINES},
        {"metafile_play_shapes", APP_GUI_METAFILE_PLAY_SHAPES},
        {"metafile_play_polygons", APP_GUI_METAFILE_PLAY_POLYGONS},
        {"metafile_play_moved", APP_GUI_METAFILE_PLAY_MOVED},
        {"metafile_play_pictures", APP_GUI_METAFILE_PLAY_PICTURES},
        {"metafile_play_floods", APP_GUI_METAFILE_PLAY_FLOODS},
        {"metafile_play_objects", APP_GUI_METAFILE_PLAY_OBJECTS},
    };

    run_self_checking_application(context, metafile_play_checks,
                                  sizeof(metafile_play_checks) / sizeof(metafile_play_checks[0]));
}

static void run_dde_pair_checks(const SuiteContext *context)
{
    static const AppCheck dde_pair_checks[] = {
        {"dde_pair_registered", APP_DDE_PAIR_REGISTERED},
        {"dde_pair_connected", APP_DDE_PAIR_CONNECTED},
        {"dde_pair_confirmed", APP_DDE_PAIR_CONFIRMED},
        {"dde_pair_requested", APP_DDE_PAIR_REQUESTED},
        {"dde_pair_poked", APP_DDE_PAIR_POKED},
        {"dde_pair_executed", APP_DDE_PAIR_EXECUTED},
        {"dde_pair_told", APP_DDE_PAIR_TOLD},
        {"dde_pair_one_at_a_time", APP_DDE_PAIR_ONE_AT_A_TIME},
        {"dde_pair_told_silently", APP_DDE_PAIR_TOLD_SILENTLY},
        {"dde_pair_several", APP_DDE_PAIR_SEVERAL},
        {"dde_pair_ended", APP_DDE_PAIR_ENDED},
        {"dde_pair_no_atom", APP_DDE_PAIR_NO_ATOM},
    };

    run_self_checking_application(context, dde_pair_checks,
                                  sizeof(dde_pair_checks) / sizeof(dde_pair_checks[0]));
}

static void run_views_scroll_checks(const SuiteContext *context)
{
    static const AppCheck views_checks[] = {
        {"views_many", APP_VIEWS_SCROLL_MANY},       {"views_rows", APP_VIEWS_SCROLL_ROWS},
        {"views_bar", APP_VIEWS_SCROLL_BAR},         {"views_visible", APP_VIEWS_SCROLL_VISIBLE},
        {"views_desktop", APP_VIEWS_SCROLL_DESKTOP},
    };

    run_self_checking_application(context, views_checks,
                                  sizeof(views_checks) / sizeof(views_checks[0]));
}

static void run_views_modes_checks(const SuiteContext *context)
{
    static const AppCheck views_checks[] = {
        {"views_small", APP_VIEWS_MODES_SMALL},
        {"views_list", APP_VIEWS_MODES_LIST},
        {"views_back", APP_VIEWS_MODES_BACK},
        {"views_across", APP_VIEWS_MODES_ACROSS},
    };

    run_self_checking_application(context, views_checks,
                                  sizeof(views_checks) / sizeof(views_checks[0]));
}

static void run_views_header_checks(const SuiteContext *context)
{
    static const AppCheck views_checks[] = {
        {"views_header_layout", APP_VIEWS_HEADER_LAYOUT},
        {"views_header_items", APP_VIEWS_HEADER_ITEMS},
        {"views_header_click", APP_VIEWS_HEADER_CLICK},
        {"views_header_drag", APP_VIEWS_HEADER_DRAG},
        {"views_header_fit", APP_VIEWS_HEADER_FIT},
    };

    run_self_checking_application(context, views_checks,
                                  sizeof(views_checks) / sizeof(views_checks[0]));
}

static void run_views_details_checks(const SuiteContext *context)
{
    static const AppCheck views_checks[] = {
        {"views_details_rows", APP_VIEWS_DETAILS_ROWS},
        {"views_details_width", APP_VIEWS_DETAILS_WIDTH},
        {"views_details_click", APP_VIEWS_DETAILS_CLICK},
        {"views_details_fit", APP_VIEWS_DETAILS_FIT},
        {"views_details_sort", APP_VIEWS_DETAILS_SORT},
        {"views_details_band", APP_VIEWS_DETAILS_BAND},
        {"views_details_overhang", APP_VIEWS_DETAILS_OVERHANG},
    };

    run_self_checking_application(context, views_checks,
                                  sizeof(views_checks) / sizeof(views_checks[0]));
}

static void run_views_label_checks(const SuiteContext *context)
{
    static const AppCheck views_checks[] = {
        {"views_label_begin", APP_VIEWS_LABEL_BEGIN},
        {"views_label_wrap", APP_VIEWS_LABEL_WRAP},
        {"views_label_enter", APP_VIEWS_LABEL_ENTER},
        {"views_label_escape", APP_VIEWS_LABEL_ESCAPE},
        {"views_label_again", APP_VIEWS_LABEL_AGAIN},
        {"views_label_kept", APP_VIEWS_LABEL_KEPT},
        {"views_label_emptied", APP_VIEWS_LABEL_EMPTIED},
    };

    run_self_checking_application(context, views_checks,
                                  sizeof(views_checks) / sizeof(views_checks[0]));
}

static void run_views_select_checks(const SuiteContext *context)
{
    static const AppCheck views_checks[] = {
        {"views_select_control", APP_VIEWS_SELECT_CONTROL},
        {"views_select_band", APP_VIEWS_SELECT_BAND},
        {"views_select_typed", APP_VIEWS_SELECT_TYPED},
        {"views_select_again", APP_VIEWS_SELECT_AGAIN},
        {"views_select_right", APP_VIEWS_SELECT_RIGHT},
    };

    run_self_checking_application(context, views_checks,
                                  sizeof(views_checks) / sizeof(views_checks[0]));
}

static void run_views_threads_checks(const SuiteContext *context)
{
    static const AppCheck thread_checks[] = {
        {"views_threads_lists", APP_VIEWS_THREADS_LISTS},
    };

    run_self_checking_application(context, thread_checks,
                                  sizeof(thread_checks) / sizeof(thread_checks[0]));
}

static void run_views_status_checks(const SuiteContext *context)
{
    static const AppCheck status_checks[] = {
        {"views_status_placed", APP_VIEWS_STATUS_PLACED},
        {"views_status_parts", APP_VIEWS_STATUS_PARTS},
        {"views_status_texts", APP_VIEWS_STATUS_TEXTS},
        {"views_status_simple", APP_VIEWS_STATUS_SIMPLE},
    };

    run_self_checking_application(context, status_checks,
                                  sizeof(status_checks) / sizeof(status_checks[0]));
}

static void run_views_status_sized_checks(const SuiteContext *context)
{
    static const AppCheck sized_checks[] = {
        {"views_status_wider", APP_VIEWS_STATUS_WIDER},
        {"views_status_narrower", APP_VIEWS_STATUS_NARROWER},
        {"views_status_taller", APP_VIEWS_STATUS_TALLER},
    };

    run_self_checking_application(context, sized_checks,
                                  sizeof(sized_checks) / sizeof(sized_checks[0]));
}

static void run_views_cursor_checks(const SuiteContext *context)
{
    static const AppCheck cursor_checks[] = {
        {"views_cursor_list", APP_VIEWS_CURSOR_LIST},
        {"views_cursor_tabs", APP_VIEWS_CURSOR_TABS},
        {"views_cursor_header", APP_VIEWS_CURSOR_HEADER},
        {"views_cursor_divider", APP_VIEWS_CURSOR_DIVIDER},
    };

    run_self_checking_application(context, cursor_checks,
                                  sizeof(cursor_checks) / sizeof(cursor_checks[0]));
}

static void run_views_toolbar_checks(const SuiteContext *context)
{
    static const AppCheck toolbar_checks[] = {
        {"views_toolbar_laid", APP_VIEWS_TOOLBAR_LAID},
        {"views_toolbar_states", APP_VIEWS_TOOLBAR_STATES},
        {"views_toolbar_click", APP_VIEWS_TOOLBAR_CLICK},
        {"views_toolbar_tip", APP_VIEWS_TOOLBAR_TIP},
        {"views_toolbar_divider", APP_VIEWS_TOOLBAR_DIVIDER},
        {"views_toolbar_owned", APP_VIEWS_TOOLBAR_OWNED},
    };

    run_self_checking_application(context, toolbar_checks,
                                  sizeof(toolbar_checks) / sizeof(toolbar_checks[0]));
}

static void run_views_across_checks(const SuiteContext *context)
{
    static const AppCheck across_checks[] = {
        {"views_across_details", APP_VIEWS_ACROSS_DETAILS},
        {"views_across_list", APP_VIEWS_ACROSS_LIST},
        {"views_across_changed", APP_VIEWS_ACROSS_CHANGED},
    };

    run_self_checking_application(context, across_checks,
                                  sizeof(across_checks) / sizeof(across_checks[0]));
}

static void run_views_wheel_checks(const SuiteContext *context)
{
    static const AppCheck wheel_checks[] = {
        {"views_wheel_icons", APP_VIEWS_WHEEL_ICONS},
        {"views_wheel_page", APP_VIEWS_WHEEL_PAGE},
        {"views_wheel_details", APP_VIEWS_WHEEL_DETAILS},
        {"views_wheel_list", APP_VIEWS_WHEEL_LIST},
        {"views_wheel_left", APP_VIEWS_WHEEL_LEFT},
    };

    run_self_checking_application(context, wheel_checks,
                                  sizeof(wheel_checks) / sizeof(wheel_checks[0]));
}

static void run_views_tabs_checks(const SuiteContext *context)
{
    static const AppCheck tabs_checks[] = {
        {"views_tabs_width", APP_VIEWS_TABS_WIDTH},
    };

    run_self_checking_application(context, tabs_checks,
                                  sizeof(tabs_checks) / sizeof(tabs_checks[0]));
}

static void run_views_arrange_checks(const SuiteContext *context)
{
    static const AppCheck views_checks[] = {
        {"views_arrange_placed", APP_VIEWS_ARRANGE_PLACED},
        {"views_arrange_lined", APP_VIEWS_ARRANGE_LINED},
        {"views_arrange_new", APP_VIEWS_ARRANGE_NEW},
        {"views_arrange_grid", APP_VIEWS_ARRANGE_GRID},
        {"views_arrange_auto", APP_VIEWS_ARRANGE_AUTO},
        {"views_arrange_sorted", APP_VIEWS_ARRANGE_SORTED},
    };

    run_self_checking_application(context, views_checks,
                                  sizeof(views_checks) / sizeof(views_checks[0]));
}

static void run_desktop_files_checks(const SuiteContext *context)
{
    static const AppCheck desktop_checks[] = {
        {"desktop_files_listed", APP_DESKTOP_FILES_LISTED},
        {"desktop_files_renamed", APP_DESKTOP_FILES_RENAMED},
        {"desktop_files_new", APP_DESKTOP_FILES_NEW},
        {"desktop_files_deleted", APP_DESKTOP_FILES_DELETED},
        {"desktop_files_arrange", APP_DESKTOP_FILES_ARRANGE},
        {"desktop_files_special", APP_DESKTOP_FILES_SPECIAL},
    };

    run_volume_checks(context, desktop_checks, sizeof(desktop_checks) / sizeof(desktop_checks[0]),
                      2, false);
}

static void run_close_window_checks(const SuiteContext *context)
{
    static const AppCheck close_checks[] = {
        {"close_shown_elsewhere", APP_CLOSE_SHOWN_ELSEWHERE},
        {"close_active", APP_CLOSE_ACTIVE},
        {"close_told", APP_CLOSE_TOLD},
        {"close_minimized", APP_CLOSE_MINIMIZED},
        {"close_inactive", APP_CLOSE_INACTIVE},
        {"close_child", APP_CLOSE_CHILD},
        {"close_elsewhere", APP_CLOSE_ELSEWHERE},
        {"close_boxless", APP_CLOSE_BOXLESS},
        {"close_restored_elsewhere", APP_CLOSE_RESTORED_ELSEWHERE},
        {"close_maximized", APP_CLOSE_MAXIMIZED},
        {"close_dead", APP_CLOSE_DEAD},
        {"close_stack_balance", APP_CLOSE_STACK_BALANCE},
    };

    run_self_checking_application(context, close_checks,
                                  sizeof(close_checks) / sizeof(close_checks[0]));
}

static void run_arrange_checks(const SuiteContext *context)
{
    static const AppCheck arrange_checks[] = {
        {"arrange_cascade", APP_ARRANGE_CASCADE},
        {"arrange_cascade_rect", APP_ARRANGE_CASCADE_RECT},
        {"arrange_tile", APP_ARRANGE_TILE},
        {"arrange_tile_skip", APP_ARRANGE_TILE_SKIP},
        {"arrange_windows", APP_ARRANGE_WINDOWS},
        {"arrange_kids", APP_ARRANGE_KIDS},
        {"arrange_kids_cascade", APP_ARRANGE_KIDS_CASCADE},
        {"arrange_windows_kids", APP_ARRANGE_WINDOWS_KIDS},
        {"arrange_barred", APP_ARRANGE_BARRED},
        {"arrange_iconic", APP_ARRANGE_ICONIC},
        {"arrange_stack_balance", APP_ARRANGE_STACK_BALANCE},
        {"arrange_popup", APP_ARRANGE_POPUP},
    };

    run_self_checking_application(context, arrange_checks,
                                  sizeof(arrange_checks) / sizeof(arrange_checks[0]));
}

static void run_unnamed_checks(const SuiteContext *context)
{
    static const AppCheck unnamed_checks[] = {
        {"unnamed_bound", APP_UNNAMED_BOUND},
        {"unnamed_no_font", APP_UNNAMED_NO_FONT},
        {"unnamed_path", APP_UNNAMED_PATH},
        {"unnamed_hook", APP_UNNAMED_HOOK},
        {"unnamed_shfree", APP_UNNAMED_SHFREE},
        {"unnamed_stack_balance", APP_UNNAMED_STACK_BALANCE},
    };

    run_self_checking_application(context, unnamed_checks,
                                  sizeof(unnamed_checks) / sizeof(unnamed_checks[0]));
}

static void run_run_box_checks(const SuiteContext *context)
{
    static const AppCheck run_box_checks[] = {
        {"run_box_shape", APP_RUN_BOX_SHAPE},
        {"run_box_enable", APP_RUN_BOX_ENABLE},
        {"run_box_cancel", APP_RUN_BOX_CANCEL},
        {"run_box_run", APP_RUN_BOX_RUN},
        {"run_box_offered", APP_RUN_BOX_OFFERED},
        {"run_box_flags", APP_RUN_BOX_FLAGS},
        {"run_box_stack_balance", APP_RUN_BOX_STACK_BALANCE},
        {"run_box_again", APP_RUN_BOX_AGAIN},
        {"run_box_missing", APP_RUN_BOX_MISSING},
    };

    run_self_checking_application(context, run_box_checks,
                                  sizeof(run_box_checks) / sizeof(run_box_checks[0]));
}

static void run_taskman_checks(const SuiteContext *context)
{
    static const AppCheck taskman_checks[] = {
        {"taskman_started", APP_TASKMAN_STARTED},   {"taskman_listed", APP_TASKMAN_LISTED},
        {"taskman_cascaded", APP_TASKMAN_CASCADED}, {"taskman_minimized", APP_TASKMAN_MINIMIZED},
        {"taskman_switched", APP_TASKMAN_SWITCHED}, {"taskman_boxes", APP_TASKMAN_BOXES},
        {"taskman_kept", APP_TASKMAN_KEPT},
    };

    run_self_checking_application(context, taskman_checks,
                                  sizeof(taskman_checks) / sizeof(taskman_checks[0]));
}

static void run_cut_brush_checks(const SuiteContext *context)
{
    static const AppCheck cut_brush_checks[] = {
        {"cut_brush_named", APP_CUT_BRUSH_NAMED},
        {"cut_brush_drawn", APP_CUT_BRUSH_DRAWN},
        {"cut_brush_gone", APP_CUT_BRUSH_GONE},
    };

    run_self_checking_application(context, cut_brush_checks,
                                  sizeof(cut_brush_checks) / sizeof(cut_brush_checks[0]));
}

static void run_palette_tools_checks(const SuiteContext *context)
{
    static const AppCheck palette_tools_checks[] = {
        {"palette_tools_fills", APP_PALETTE_TOOLS_FILLS},
        {"palette_tools_lines", APP_PALETTE_TOOLS_LINES},
        {"palette_tools_makers", APP_PALETTE_TOOLS_MAKERS},
        {"palette_tools_as_set", APP_PALETTE_TOOLS_AS_SET},
        {"palette_tools_past_end", APP_PALETTE_TOOLS_PAST_END},
        {"palette_tools_described", APP_PALETTE_TOOLS_DESCRIBED},
        {"palette_tools_erased", APP_PALETTE_TOOLS_ERASED},
        {"palette_tools_statics", APP_PALETTE_TOOLS_STATICS},
        {"palette_tools_edits", APP_PALETTE_TOOLS_EDITS},
        {"palette_tools_lists", APP_PALETTE_TOOLS_LISTS},
        {"palette_tools_bar", APP_PALETTE_TOOLS_BAR},
        {"palette_tools_by_default", APP_PALETTE_TOOLS_BY_DEFAULT},
    };

    run_self_checking_application(context, palette_tools_checks,
                                  sizeof(palette_tools_checks) / sizeof(palette_tools_checks[0]));
}

static void run_animated_rects_checks(const SuiteContext *context)
{
    static const AppCheck animated_checks[] = {
        {"animated_at_once", APP_ANIMATED_AT_ONCE},
        {"animated_caption", APP_ANIMATED_CAPTION},
        {"animated_refused", APP_ANIMATED_REFUSED},
        {"animated_stack_balance", APP_ANIMATED_STACK_BALANCE},
    };

    run_self_checking_application(context, animated_checks,
                                  sizeof(animated_checks) / sizeof(animated_checks[0]));
}

static void run_exit_box_checks(const SuiteContext *context)
{
    static const AppCheck exit_box_checks[] = {
        {"exit_box_fake_desktop", APP_EXIT_BOX_FAKE_DESKTOP},
        {"exit_box_shape", APP_EXIT_BOX_SHAPE},
        {"exit_box_dimmed", APP_EXIT_BOX_DIMMED},
        {"exit_box_nested", APP_EXIT_BOX_NESTED},
        {"exit_box_cancel", APP_EXIT_BOX_CANCEL},
        {"exit_box_stack_balance", APP_EXIT_BOX_STACK_BALANCE},
        {"exit_box_choice", APP_EXIT_BOX_CHOICE},
    };

    run_self_checking_application(context, exit_box_checks,
                                  sizeof(exit_box_checks) / sizeof(exit_box_checks[0]));
}

static void run_end_session_checks(const SuiteContext *context)
{
    static const AppCheck end_session_checks[] = {
        {"end_session_refused", APP_END_SESSION_REFUSED},
        {"end_session_told", APP_END_SESSION_TOLD},
        {"end_session_shut_down", APP_END_SESSION_SHUT_DOWN},
        {"end_session_goes_on", APP_END_SESSION_GOES_ON},
        {"end_session_asker_ended", APP_END_SESSION_ASKER_ENDED},
        {"end_session_stack_balance", APP_END_SESSION_STACK_BALANCE},
    };

    run_self_checking_application(context, end_session_checks,
                                  sizeof(end_session_checks) / sizeof(end_session_checks[0]));
}

static void run_gui_extract_icon_checks(const SuiteContext *context)
{
    static const AppCheck extract_checks[] = {
        {"extract_count", APP_EXTRACT_COUNT},       {"extract_first", APP_EXTRACT_FIRST},
        {"extract_numbered", APP_EXTRACT_NUMBERED}, {"extract_both", APP_EXTRACT_BOTH},
        {"extract_none", APP_EXTRACT_NONE},
    };

    run_self_checking_application(context, extract_checks,
                                  sizeof(extract_checks) / sizeof(extract_checks[0]));
}

/*
 * ADR-276: the VM host's native backend, built into the fixture, runs 16-bit
 * code on the LDT that calls it through entry stubs by each convention, calls
 * back into 16-bit code from inside an entry, and hands back what it borrowed;
 * and serves that code's faults: raw interrupts, the virtual interrupt flag,
 * ports, HLT, INT 3, one two levels deep, a divide error and a short stack.
 */
static void run_gui_vm_pm16_checks(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"pm16_pascal", APP_PM16_PASCAL},
        {"pm16_register", APP_PM16_REGISTER},
        {"pm16_cdecl", APP_PM16_CDECL},
        {"pm16_nested", APP_PM16_NESTED},
        {"pm16_catch", APP_PM16_CATCH},
        {"pm16_nulled", APP_PM16_NULLED},
        {"pm16_stopped", APP_PM16_STOPPED},
        {"pm16_restored", APP_PM16_RESTORED},
        {"pm16_interrupts", APP_PM16_INTERRUPTS},
        {"pm16_flag", APP_PM16_FLAG},
        {"pm16_ports", APP_PM16_PORTS},
        {"pm16_halt", APP_PM16_HALT},
        {"pm16_deep", APP_PM16_DEEP},
        {"pm16_divide", APP_PM16_DIVIDE},
        {"pm16_exhausted", APP_PM16_EXHAUSTED},
    };

    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
}

static void run_gui_minimize_checks(const SuiteContext *context)
{
    static const AppCheck minimize_checks[] = {
        {"minimize_order", APP_MINIMIZE_ORDER},
        {"minimize_told", APP_MINIMIZE_TOLD},
        {"minimize_state", APP_MINIMIZE_STATE},
        {"minimize_restore", APP_MINIMIZE_RESTORE},
        {"minimize_refused", APP_MINIMIZE_REFUSED},
        {"minimize_beside", APP_MINIMIZE_BESIDE},
        {"minimize_hidden", APP_MINIMIZE_HIDDEN},
        {"minimize_uncovered", APP_MINIMIZE_UNCOVERED},
        {"minimize_next", APP_MINIMIZE_NEXT},
        {"minimize_counted", APP_MINIMIZE_COUNTED},
        {"minimize_hid_itself", APP_MINIMIZE_HID_ITSELF},
    };

    run_self_checking_application(context, minimize_checks,
                                  sizeof(minimize_checks) / sizeof(minimize_checks[0]));
}

static void run_gui_topmost_checks(const SuiteContext *context)
{
    static const AppCheck topmost_checks[] = {
        {"topmost_create", APP_TOPMOST_CREATE},     {"topmost_raise", APP_TOPMOST_RAISE},
        {"topmost_set", APP_TOPMOST_SET},           {"topmost_owned", APP_TOPMOST_OWNED},
        {"topmost_long", APP_TOPMOST_LONG},         {"topmost_bottom", APP_TOPMOST_BOTTOM},
        {"topmost_deferred", APP_TOPMOST_DEFERRED}, {"topmost_left", APP_TOPMOST_LEFT},
    };

    run_self_checking_application(context, topmost_checks,
                                  sizeof(topmost_checks) / sizeof(topmost_checks[0]));
}

/* A shell's work area, and a window maximized into it (ADR-185). */
static void run_gui_work_area_checks(const SuiteContext *context)
{
    static const AppCheck work_area_checks[] = {
        {"work_area_screen", APP_WORK_AREA_SCREEN},       {"work_area_set", APP_WORK_AREA_SET},
        {"work_area_maximized", APP_WORK_AREA_MAXIMIZED}, {"work_area_cut", APP_WORK_AREA_CUT},
        {"work_area_whole", APP_WORK_AREA_WHOLE},
    };

    run_self_checking_application(context, work_area_checks,
                                  sizeof(work_area_checks) / sizeof(work_area_checks[0]));
}

/*
 * SHELL.EXE used by a program that starts it (ADR-186), on C: with the
 * Start menu's list. The shell never waits untimed, its clock and its
 * listing of the windows being on a timer, so no scene of it can settle:
 * the program that uses it reports what it found.
 */
static void run_gui_taskbar_checks(const SuiteContext *context)
{
    static const AppCheck shell_checks[] = {
        {"shell_bar", APP_SHELL_BAR},
        {"shell_started", APP_SHELL_STARTED},
        {"shell_buttons", APP_SHELL_BUTTONS},
        {"shell_shut_down", APP_SHELL_SHUT_DOWN},
        {"shell_minimize", APP_SHELL_MINIMIZE},
        {"shell_topmost", APP_SHELL_TOPMOST},
        {"shell_band", APP_SHELL_BAND},
        {"shell_tips", APP_SHELL_TIPS},
        {"shell_start_keys", APP_SHELL_START_KEYS},
        {"shell_tree", APP_SHELL_TREE},
        {"shell_logo", APP_SHELL_LOGO},
        {"shell_box", APP_SHELL_BOX},
        {"shell_button_face", APP_SHELL_BUTTON_FACE},
        {"shell_button_tip", APP_SHELL_BUTTON_TIP},
        {"shell_alt_f4", APP_SHELL_ALT_F4},
        {"shell_asked_buttons", APP_SHELL_ASKED_BUTTONS},
    };

    run_volume_checks(context, shell_checks, sizeof(shell_checks) / sizeof(shell_checks[0]), 2,
                      false);
}

/* Icons in the notification area of our taskbar (ADR-675). */
static void run_gui_tray_icons_checks(const SuiteContext *context)
{
    static const AppCheck tray_icons_checks[] = {
        {"tray_icons_refused", APP_TRAY_ICONS_REFUSED},
        {"tray_icons_drawn", APP_TRAY_ICONS_DRAWN},
        {"tray_icons_changed", APP_TRAY_ICONS_CHANGED},
        {"tray_icons_places", APP_TRAY_ICONS_PLACES},
        {"tray_icons_silent", APP_TRAY_ICONS_SILENT},
        {"tray_icons_gone", APP_TRAY_ICONS_GONE},
        {"tray_icons_inactive", APP_TRAY_ICONS_INACTIVE},
    };

    run_volume_checks(context, tray_icons_checks,
                      sizeof(tray_icons_checks) / sizeof(tray_icons_checks[0]), 2, false);
}

/* A console program shown with CONSOLE.EXE in the boot: its console's window. */
static void run_console_view_checks(const SuiteContext *context)
{
    static const AppCheck console_view_checks[] = {
        {"view_window", APP_VIEW_WINDOW},
        {"view_owner", APP_VIEW_OWNER},
        {"view_title", APP_VIEW_TITLE},
        {"view_retitled", APP_VIEW_RETITLED},
        {"view_stack_balance", APP_VIEW_STACK_BALANCE},
    };

    spawn_shown = true;
    run_self_checking_application(context, console_view_checks,
                                  sizeof(console_view_checks) / sizeof(console_view_checks[0]));
    spawn_shown = false;
    check_view_ended();
}

/* The same answers when the program's console, and each AllocConsole makes, has a window. */
static void run_console_origin_window_checks(const SuiteContext *context)
{
    spawn_shown = true;
    run_self_checking_application(context, console_origin_checks,
                                  sizeof(console_origin_checks) / sizeof(console_origin_checks[0]));
    spawn_shown = false;
    check_view_ended();
}

/* A console program's console of its own, in a window, as a windowed program starts one. */
static void run_console_child_shown_checks(const SuiteContext *context)
{
    static const AppCheck child_shown_checks[] = {
        {"child_shown_window", APP_CHILD_SHOWN_WINDOW},
        {"child_shown_kept", APP_CHILD_SHOWN_KEPT},
        {"child_shown_handed", APP_CHILD_SHOWN_HANDED},
        {"child_shown_hidden", APP_CHILD_SHOWN_HIDDEN},
        {"child_shown_stack_balance", APP_CHILD_SHOWN_STACK_BALANCE},
    };

    run_self_checking_application(context, child_shown_checks,
                                  sizeof(child_shown_checks) / sizeof(child_shown_checks[0]));
    check_view_ended();
}

/* A console's window closed while its program runs: heard by a handler, else the program runs on.
 */
static void run_console_close_checks(const SuiteContext *context)
{
    static const AppCheck close_checks[] = {
        {"console_close_heard", APP_CONSOLE_CLOSE_HEARD},
        {"console_close_runs_on", APP_CONSOLE_CLOSE_RUNS_ON},
        {"console_close_stack_balance", APP_CONSOLE_CLOSE_STACK_BALANCE},
    };

    run_self_checking_application(context, close_checks,
                                  sizeof(close_checks) / sizeof(close_checks[0]));
    check_view_ended();
}

/* A console's new title reaches a shell as a window's does (HSHELL_REDRAW, Q84HOOK). */
static void run_console_redraw_checks(const SuiteContext *context)
{
    static const AppCheck redraw_checks[] = {
        {"console_redraw_told", APP_CONSOLE_REDRAW_TOLD},
        {"console_redraw_title", APP_CONSOLE_REDRAW_TITLE},
        {"console_redraw_stack_balance", APP_CONSOLE_REDRAW_STACK_BALANCE},
    };

    spawn_shown = true;
    run_self_checking_application(context, redraw_checks,
                                  sizeof(redraw_checks) / sizeof(redraw_checks[0]));
    spawn_shown = false;
    check_view_ended();
}

/*
 * ADR-273: a DOS program's own window, from a program with no console: it
 * stays "Finished" once the program has ended, until it is closed.
 */
static void run_dos_finished_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_finished_plain", APP_DOS_FINISHED_PLAIN},
        {"dos_finished_new_console", APP_DOS_FINISHED_NEW_CONSOLE},
        {"dos_finished_detached", APP_DOS_FINISHED_DETACHED},
        {"dos_finished_hidden", APP_DOS_FINISHED_HIDDEN},
        {"dos_finished_shell", APP_DOS_FINISHED_SHELL},
        {"dos_finished_mz", APP_DOS_FINISHED_MZ},
        {"dos_finished_unseen", APP_DOS_FINISHED_UNSEEN},
        {"dos_finished_stack_balance", APP_DOS_FINISHED_STACK_BALANCE},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
    check_view_ended();
}

/* D2: each DOS program's window takes the cascade's next place, in Auto's cell. */
static void run_dos_cascade_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_cascade_started", APP_DOS_CASCADE_STARTED},
        {"dos_cascade_placed", APP_DOS_CASCADE_PLACED},
        {"dos_cascade_sized", APP_DOS_CASCADE_SIZED},
        {"dos_cascade_stack_balance", APP_DOS_CASCADE_STACK_BALANCE},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
    check_view_ended();
}

/* ADR-343: a DOS program's window follows its text's columns and rows, as Windows 95's did. */
static void run_dos_rows_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_rows_started", APP_DOS_ROWS_STARTED},
        {"dos_rows_sized", APP_DOS_ROWS_SIZED},
        {"dos_rows_drawn", APP_DOS_ROWS_DRAWN},
        {"dos_rows_ended", APP_DOS_ROWS_ENDED},
        {"dos_rows_stack_balance", APP_DOS_ROWS_STACK_BALANCE},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
    check_view_ended();
}

/* ADR-319: a known DOS program's window carries the title APPS.INF gives it. */
static void run_dos_known_window_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_known_titled", APP_DOS_KNOWN_WINDOW_TITLED},
        {"dos_known_alone", APP_DOS_KNOWN_WINDOW_ALONE},
        {"dos_known_retitled", APP_DOS_KNOWN_WINDOW_RETITLED},
        {"dos_known_name_retitled", APP_DOS_KNOWN_WINDOW_NAME_RETITLED},
        {"dos_known_emptied", APP_DOS_KNOWN_WINDOW_EMPTIED},
        {"dos_known_stack_balance", APP_DOS_KNOWN_WINDOW_STACK_BALANCE},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
    check_view_ended();
}

/* ADR-320: a blank screen closes a finished DOS program's window; anything else keeps it. */
static void run_dos_endings_window_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_endings_lines", APP_DOS_ENDINGS_WINDOW_LINES},
        {"dos_endings_teletype", APP_DOS_ENDINGS_WINDOW_TELETYPE},
        {"dos_endings_handle_2", APP_DOS_ENDINGS_WINDOW_HANDLE_2},
        {"dos_endings_blue", APP_DOS_ENDINGS_WINDOW_BLUE},
        {"dos_endings_one_cell", APP_DOS_ENDINGS_WINDOW_ONE_CELL},
        {"dos_endings_nuls", APP_DOS_ENDINGS_WINDOW_NULS},
        {"dos_endings_mode_set", APP_DOS_ENDINGS_WINDOW_MODE_SET},
        {"dos_endings_scrolled", APP_DOS_ENDINGS_WINDOW_SCROLLED},
        {"dos_endings_blanked_low", APP_DOS_ENDINGS_WINDOW_BLANKED_LOW},
        {"dos_endings_blanked", APP_DOS_ENDINGS_WINDOW_BLANKED},
        {"dos_endings_cursor", APP_DOS_ENDINGS_WINDOW_CURSOR},
        {"dos_endings_nothing", APP_DOS_ENDINGS_WINDOW_NOTHING},
        {"dos_endings_bright", APP_DOS_ENDINGS_WINDOW_BRIGHT},
        {"dos_endings_black", APP_DOS_ENDINGS_WINDOW_BLACK},
        {"dos_endings_reverse", APP_DOS_ENDINGS_WINDOW_REVERSE},
        {"dos_endings_asked", APP_DOS_ENDINGS_WINDOW_ASKED},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
    check_view_ended();
}

/* ADR-311: a DOS program that takes the close command hears its close box, and ends. */
static void run_dos_close_aware_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_close_ended", APP_DOS_CLOSE_ENDED},
        {"dos_close_window_gone", APP_DOS_CLOSE_WINDOW_GONE},
        {"dos_close_answers", APP_DOS_CLOSE_ANSWERS},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
    check_view_ended();
}

/* D2's BT1: the window's title while a DOS program runs another, and after. */
static void run_dos_child_title_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_title_child", APP_DOS_TITLE_CHILD}, {"dos_title_nested", APP_DOS_TITLE_NESTED},
        {"dos_title_back", APP_DOS_TITLE_BACK},   {"dos_title_finished", APP_DOS_TITLE_FINISHED},
        {"dos_title_given", APP_DOS_TITLE_GIVEN},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
    check_view_ended();
}

/* ADR-328, D2's B02: a batch file's window, titled by its name, until it is closed. */
static void run_dos_bat_window_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_bat_started", APP_DOS_BAT_STARTED},
        {"dos_bat_titled", APP_DOS_BAT_TITLED},
        {"dos_bat_closed", APP_DOS_BAT_CLOSED},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
    check_view_ended();
}

/* ADR-329: ShellExecuteA starts batch files and PIFs, and their windows stay "Finished". */
static void run_dos_bat_shell_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_shell_named", APP_DOS_SHELL_NAMED},
        {"dos_shell_bare", APP_DOS_SHELL_BARE},
        {"dos_shell_pif", APP_DOS_SHELL_PIF},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
    check_view_ended();
}

/* ADR-320: a close its program took waits in the window's title for the program's answer. */
static void run_dos_closing_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_closing_said", APP_DOS_CLOSING_SAID},
        {"dos_closing_ended", APP_DOS_CLOSING_ENDED},
        {"dos_closing_taken_back", APP_DOS_CLOSING_TAKEN_BACK},
        {"dos_closing_ran_on", APP_DOS_CLOSING_RAN_ON},
        {"dos_closing_waited", APP_DOS_CLOSING_WAITED},
        {"dos_closing_left_none", APP_DOS_CLOSING_LEFT_NONE},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
    check_view_ended();
}

/* ADR-320: a DOS program that takes no close command is asked about before it is closed. */
static void run_dos_refused_close_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_refused_asked", APP_DOS_REFUSED_ASKED},
        {"dos_refused_buttons", APP_DOS_REFUSED_BUTTONS},
        {"dos_refused_lines", APP_DOS_REFUSED_LINES},
        {"dos_refused_kept", APP_DOS_REFUSED_KEPT},
        {"dos_refused_ended", APP_DOS_REFUSED_ENDED},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
    check_view_ended();
}

/* ADR-320: the first key typed at a DOS program that has ended is told so, once. */
static void run_dos_terminated_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_terminated_click", APP_DOS_TERMINATED_CLICK},
        {"dos_terminated_told", APP_DOS_TERMINATED_TOLD},
        {"dos_terminated_button", APP_DOS_TERMINATED_BUTTON},
        {"dos_terminated_lines", APP_DOS_TERMINATED_LINES},
        {"dos_terminated_once", APP_DOS_TERMINATED_ONCE},
        {"dos_terminated_closed", APP_DOS_TERMINATED_CLOSED},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
    check_view_ended();
}

/* ADR-321: what a DOS program's PIF says of its window's end and of its close. */
static void run_dos_pif_window_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_pif_closes", APP_DOS_PIF_WINDOW_CLOSES},
        {"dos_pif_titled", APP_DOS_PIF_WINDOW_TITLED},
        {"dos_pif_asked", APP_DOS_PIF_WINDOW_ASKED},
        {"dos_pif_unasked", APP_DOS_PIF_WINDOW_UNASKED},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
    check_view_ended();
}

/* ADR-322: a finished DOS window closed hands the foreground to the window active before it. */
static void run_dos_closed_active_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_closed_front", APP_DOS_CLOSED_FRONT},
        {"dos_closed_spoof", APP_DOS_CLOSED_SPOOF},
        {"dos_closed_gone", APP_DOS_CLOSED_GONE},
        {"dos_closed_active", APP_DOS_CLOSED_ACTIVE},
        {"dos_closed_keys", APP_DOS_CLOSED_KEYS},
        {"dos_closed_captured", APP_DOS_CLOSED_CAPTURED},
        {"dos_closed_shared", APP_DOS_CLOSED_SHARED},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
    check_view_ended();
}

/* ADR-319, ADR-320: Windows 95's EDIT under Windows 95's own list: its title, its exit. */
static void run_dos_edit_known_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_edit_known_titled", APP_DOS_EDIT_KNOWN_TITLED},
        {"dos_edit_known_exited", APP_DOS_EDIT_KNOWN_EXITED},
        {"dos_edit_known_closed", APP_DOS_EDIT_KNOWN_CLOSED},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
    check_view_ended();
}

/* ADR-273: an MZ program writes into the handles it is given; a .COM stays on its console. */
static void run_dos_redirect_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_redirect_mz", APP_DOS_REDIRECT_MZ},
        {"dos_redirect_com", APP_DOS_REDIRECT_COM},
        {"dos_redirect_char", APP_DOS_REDIRECT_CHAR},
        {"dos_redirect_path", APP_DOS_REDIRECT_PATH},
        {"dos_redirect_stack_balance", APP_DOS_REDIRECT_STACK_BALANCE},
    };

    run_volume_checks(context, checks, sizeof(checks) / sizeof(checks[0]), 2, false);
    check_view_ended();
}

/* A windowed program that makes itself a console, as Q57CON does. */
static void run_console_window_checks(const SuiteContext *context)
{
    static const AppCheck console_window_checks[] = {
        {"window_alloc", APP_WINDOW_ALLOC},
        {"window_found", APP_WINDOW_FOUND},
        {"window_owner", APP_WINDOW_OWNER},
        {"window_class", APP_WINDOW_CLASS},
        {"window_placed", APP_WINDOW_PLACED},
        {"window_foreground", APP_WINDOW_FOREGROUND},
        {"window_toolbar", APP_WINDOW_TOOLBAR},
        {"window_lingers", APP_WINDOW_LINGERS},
        {"window_stack_balance", APP_WINDOW_STACK_BALANCE},
    };

    run_self_checking_application(context, console_window_checks,
                                  sizeof(console_window_checks) / sizeof(console_window_checks[0]));
    check_view_ended();
}

/* A windowed program that chooses every item of its console window's font list (D2). */
static void run_console_fonts_checks(const SuiteContext *context)
{
    static const AppCheck console_fonts_checks[] = {
        {"fonts_found", APP_FONTS_FOUND},
        {"fonts_list", APP_FONTS_LIST},
        {"fonts_box", APP_FONTS_BOX},
        {"fonts_dropped", APP_FONTS_DROPPED},
        {"fonts_drops", APP_FONTS_DROPS},
        {"fonts_sized", APP_FONTS_SIZED},
        {"fonts_set_inert", APP_FONTS_SET_INERT},
        {"fonts_auto_keeps", APP_FONTS_AUTO_KEEPS},
        {"fonts_keys_back", APP_FONTS_KEYS_BACK},
        {"fonts_limits", APP_FONTS_LIMITS},
        {"fonts_stack_balance", APP_FONTS_STACK_BALANCE},
        {"fonts_auto_follows", APP_FONTS_AUTO_FOLLOWS},
        {"fonts_chosen_stays", APP_FONTS_CHOSEN_STAYS},
        {"fonts_largest_stays", APP_FONTS_LARGEST_STAYS},
    };

    run_self_checking_application(context, console_fonts_checks,
                                  sizeof(console_fonts_checks) / sizeof(console_fonts_checks[0]));
    check_view_ended();
}

/* A windowed program whose console window starts on a work area of its choosing (D2). */
static void run_console_auto_checks(const SuiteContext *context)
{
    static const AppCheck console_auto_checks[] = {
        {"auto_found", APP_AUTO_FOUND},
        {"auto_start", APP_AUTO_START},
        {"auto_stack_balance", APP_AUTO_STACK_BALANCE},
    };

    run_self_checking_application(context, console_auto_checks,
                                  sizeof(console_auto_checks) / sizeof(console_auto_checks[0]));
    check_view_ended();
}

#endif

static void run_privprofile_checks(const SuiteContext *context)
{
    static const AppCheck privprofile_checks[] = {
        {"privprofile_defaults", APP_PRIVPROFILE_DEFAULTS},
        {"privprofile_strings", APP_PRIVPROFILE_STRINGS},
        {"privprofile_lists", APP_PRIVPROFILE_LISTS},
        {"privprofile_numbers", APP_PRIVPROFILE_NUMBERS},
        {"privprofile_files", APP_PRIVPROFILE_FILES},
        {"privprofile_stack_balance", APP_PRIVPROFILE_STACK_BALANCE},
        {"privprofile_windows", APP_PRIVPROFILE_WINDOWS},
        {"privprofile_system", APP_PRIVPROFILE_SYSTEM},
        {"privprofile_section", APP_PRIVPROFILE_SECTION},
    };

    run_self_checking_application(context, privprofile_checks,
                                  sizeof(privprofile_checks) / sizeof(privprofile_checks[0]));
}

static void run_resdata_checks(const SuiteContext *context)
{
    static const AppCheck resdata_checks[] = {
        {"resdata_found", APP_RESDATA_FOUND},
        {"resdata_missing", APP_RESDATA_MISSING},
        {"resdata_nulls", APP_RESDATA_NULLS},
        {"resdata_stack_balance", APP_RESDATA_STACK_BALANCE},
        {"resdata_languages", APP_RESDATA_LANGUAGES},
        {"resdata_ex_languages", APP_RESDATA_EX_LANGUAGES},
    };

    run_self_checking_application(context, resdata_checks,
                                  sizeof(resdata_checks) / sizeof(resdata_checks[0]));
}

static void run_movefileex_checks(const SuiteContext *context)
{
    static const AppCheck movefileex_checks[] = {
        {"movefileex_flags", APP_MOVEFILEEX_FLAGS},
        {"movefileex_nulls", APP_MOVEFILEEX_NULLS},
        {"movefileex_unreadable", APP_MOVEFILEEX_UNREADABLE},
        {"movefileex_stack_balance", APP_MOVEFILEEX_STACK_BALANCE},
    };

    run_self_checking_application(context, movefileex_checks,
                                  sizeof(movefileex_checks) / sizeof(movefileex_checks[0]));
}

static void run_format_message_checks(const SuiteContext *context)
{
    static const AppCheck format_checks[] = {
        {"format_string", APP_FORMAT_STRING},
        {"format_system", APP_FORMAT_SYSTEM},
        {"format_module", APP_FORMAT_MODULE},
        {"format_buffer", APP_FORMAT_BUFFER},
        {"format_computer", APP_FORMAT_COMPUTER},
        {"format_stack_balance", APP_FORMAT_STACK_BALANCE},
    };

    run_self_checking_application(context, format_checks,
                                  sizeof(format_checks) / sizeof(format_checks[0]));
}

static void run_muldiv_checks(const SuiteContext *context)
{
    static const AppCheck muldiv_checks[] = {
        {"muldiv_rounded", APP_MULDIV_ROUNDED},
        {"muldiv_refused", APP_MULDIV_REFUSED},
        {"muldiv_last_error", APP_MULDIV_LAST_ERROR},
        {"muldiv_stack_balance", APP_MULDIV_STACK_BALANCE},
    };

    run_self_checking_application(context, muldiv_checks,
                                  sizeof(muldiv_checks) / sizeof(muldiv_checks[0]));
}

static void run_lstr_checks(const SuiteContext *context)
{
    static const AppCheck lstr_checks[] = {
        {"lstr_length", APP_LSTR_LENGTH},
        {"lstr_copy", APP_LSTR_COPY},
        {"lstr_join", APP_LSTR_JOIN},
        {"lstr_compare", APP_LSTR_COMPARE},
        {"lstr_last_error", APP_LSTR_LAST_ERROR},
        {"lstr_stack_balance", APP_LSTR_STACK_BALANCE},
        {"lstr_word_sort", APP_LSTR_WORD_SORT},
        {"lstr_copy_limited", APP_LSTR_COPY_LIMITED},
        {"lstr_wide_length", APP_LSTR_WIDE_LENGTH},
    };

    run_self_checking_application(context, lstr_checks,
                                  sizeof(lstr_checks) / sizeof(lstr_checks[0]));
}

/*
 * Entry points called by the kernel itself run on the program's primary
 * thread, which is the one whose last error they set, before the program is
 * entered. The error they leave is put back to what a new thread starts with,
 * so the program sees the same block it would have seen without them. The
 * pages their arguments live in are given back too, so the program's own
 * allocations land where they would have without these checks.
 */
static void run_kernel_issued_checks(void (*checks)(const ProgramMemory *))
{
    uint8_t *base = k32_VirtualAlloc(NULL, PROGRAM_MEMORY_PAGES * VM_PAGE_SIZE,
                                     MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);

    if (base == NULL) {
        qemu_test_check("kernel_issued_arguments", false);
        return;
    }

    ProgramMemory memory = {(KernelIssuedArguments *) base, base + VM_PAGE_SIZE,
                            base + 2 * VM_PAGE_SIZE};

    if (!k32_VirtualProtect(memory.read_only, VM_PAGE_SIZE, PAGE_READONLY,
                            &memory.arguments->old_protect) ||
        !k32_VirtualProtect(memory.no_access, VM_PAGE_SIZE, PAGE_NOACCESS,
                            &memory.arguments->old_protect)) {
        qemu_test_check("kernel_issued_arguments", false);
        return;
    }

    memcpy(memory.arguments->text, rejected_text, sizeof(rejected_text));

    checks(&memory);

    k32_VirtualFree(base, 0, MEM_RELEASE);
    thread_set_last_error(ERROR_SUCCESS);
}

/*
 * M8: output produced through Win32 rather than through kernel logging. What
 * the program wrote is asserted by the harness against the log, and whether its
 * own calls behaved is asserted by the program, which reports it as an exit
 * code.
 */
static void run_write_file_checks(const SuiteContext *context)
{
    const BootObject *application;
    PhysRange stack;

    if (!prepare_application(context, &application)) {
        qemu_test_check("stdout_handle", false);
        return;
    }

    pe_error_t error = load_application(context, application, &stack);

    if (error != PeOk) {
        process_report_load_error(process_current(), error);
        qemu_test_check("app_write_result", false);
        return;
    }

    run_kernel_issued_checks(check_handle_and_write_errors);

    if (!run_program(stack)) {
        qemu_test_check("app_write_result", false);
        return;
    }

    /*
     * The program exits zero only if every call it made returned what it should
     * have and took the right number of argument bytes off the stack. Its own
     * verdict is the only one that can see the stack it was standing on.
     */
    qemu_test_check("app_write_result", process_exit_code() == 0);
}

/*
 * None of these may consume input: the program runs afterwards and has to
 * echo all of it. Every call but the zero-byte one fails before it gets to the
 * device, and the zero-byte one asks the device for nothing.
 */
static void check_read_errors(const ProgramMemory *memory)
{
    KernelIssuedArguments *arguments = memory->arguments;
    uint8_t *buffer = arguments->buffer;
    DWORD *read = &arguments->count;
    DWORD input = k32_GetStdHandle(STD_INPUT_HANDLE);
    DWORD output = k32_GetStdHandle(STD_OUTPUT_HANDLE);

    memset(buffer, 0x5A, sizeof(arguments->buffer));
    *read = 0xFFFFFFFFU;

    thread_set_last_error(LAST_ERROR_SENTINEL);
    qemu_test_check("read_overlapped_rejected",
                    k32_ReadFile(input, buffer, sizeof(arguments->buffer), read,
                                 &arguments->overlapped) == FALSE &&
                        thread_last_error() == ERROR_INVALID_PARAMETER);

    thread_set_last_error(LAST_ERROR_SENTINEL);
    qemu_test_check("read_null_count",
                    k32_ReadFile(input, buffer, sizeof(arguments->buffer), NULL, NULL) == FALSE &&
                        thread_last_error() == ERROR_INVALID_PARAMETER);

    *read = 0xFFFFFFFFU;
    thread_set_last_error(LAST_ERROR_SENTINEL);
    qemu_test_check("read_null_buffer", k32_ReadFile(input, NULL, 4, read, NULL) == FALSE &&
                                            thread_last_error() == ERROR_INVALID_PARAMETER &&
                                            *read == 0);

    /*
     * A buffer the program could not write, read-only or its own no-access
     * page, is refused before the device gives up a byte, so the program still
     * echoes all of its input afterwards. The count is cleared all the same.
     */
    *read = 0xFFFFFFFFU;
    thread_set_last_error(LAST_ERROR_SENTINEL);
    bool read_only = k32_ReadFile(input, memory->read_only, 4, read, NULL) == FALSE &&
                     thread_last_error() == ERROR_NOACCESS && *read == 0;

    thread_set_last_error(LAST_ERROR_SENTINEL);
    read_only = read_only && k32_ReadFile(input, memory->no_access, 4, read, NULL) == FALSE &&
                thread_last_error() == ERROR_NOACCESS;

    thread_set_last_error(LAST_ERROR_SENTINEL);
    read_only =
        read_only &&
        k32_ReadFile(input, buffer, sizeof(arguments->buffer), memory->read_only, NULL) == FALSE &&
        thread_last_error() == ERROR_NOACCESS;

    qemu_test_check("read_readonly_buffer", read_only);

    /* The count is cleared on a failure too, so a caller that trusts it reads nothing. */
    *read = 0xFFFFFFFFU;
    thread_set_last_error(LAST_ERROR_SENTINEL);
    qemu_test_check("read_bad_handle",
                    k32_ReadFile(2, buffer, sizeof(arguments->buffer), read, NULL) == FALSE &&
                        thread_last_error() == ERROR_INVALID_HANDLE && *read == 0);

    *read = 0xFFFFFFFFU;
    thread_set_last_error(LAST_ERROR_SENTINEL);
    qemu_test_check("read_stdout_denied",
                    k32_ReadFile(output, buffer, sizeof(arguments->buffer), read, NULL) == FALSE &&
                        thread_last_error() == ERROR_ACCESS_DENIED && *read == 0 &&
                        buffer[0] == 0x5A);

    *read = 0xFFFFFFFFU;
    thread_set_last_error(LAST_ERROR_SENTINEL);
    qemu_test_check("read_zero_bytes", k32_ReadFile(input, buffer, 0, read, NULL) == TRUE &&
                                           *read == 0 && buffer[0] == 0x5A);
}

/*
 * The program has read to the end by now, so a read from here has to say the
 * input is over, and say it as a success that sets no error.
 */
static void check_read_after_program(const ProgramMemory *memory)
{
    KernelIssuedArguments *arguments = memory->arguments;

    memset(arguments->buffer, 0x5A, sizeof(arguments->buffer));
    arguments->count = 0xFFFFFFFFU;
    thread_set_last_error(LAST_ERROR_SENTINEL);

    BOOL result = k32_ReadFile(k32_GetStdHandle(STD_INPUT_HANDLE), arguments->buffer,
                               sizeof(arguments->buffer), &arguments->count, NULL);

    qemu_test_check("read_end_of_input",
                    result == TRUE && arguments->count == 0 && arguments->buffer[0] == 0x5A);
    qemu_test_check("read_keeps_last_error", thread_last_error() == LAST_ERROR_SENTINEL);
}

static void run_read_file_checks(const SuiteContext *context)
{
    const BootObject *application;
    PhysRange stack;

    if (!prepare_application(context, &application)) {
        qemu_test_check("app_read_result", false);
        return;
    }

    pe_error_t error = load_application(context, application, &stack);

    if (error != PeOk) {
        process_report_load_error(process_current(), error);
        qemu_test_check("app_read_result", false);
        return;
    }

    run_kernel_issued_checks(check_read_errors);

    if (!run_program(stack)) {
        qemu_test_check("app_read_result", false);
        return;
    }

    qemu_test_check("app_read_result", process_exit_code() == 0);

    run_kernel_issued_checks(check_read_after_program);
}

/*
 * Every HIGHLOW site, read out of the file rather than the image, so
 * the suite learns them without going through anything the loader produced.
 */
static uint32_t reloc_sites[RELOC_SITES_CAPACITY];
static size_t reloc_sites_len;

static const uint8_t *file_bytes_at_rva(uint32_t rva, uint32_t length)
{
    const PeHeaders *headers = &process_loaded_image()->headers;

    for (size_t i = 0; i < headers->sections_len; i++) {
        const PeSection *section = &headers->sections[i];
        uint32_t copied = pe_section_copy_size(section);

        if (rva >= section->virtual_address &&
            (uint64_t) rva + length <= (uint64_t) section->virtual_address + copied) {
            return phys_to_virt(process_loaded_image()->file.base + section->pointer_to_raw_data +
                                (rva - section->virtual_address));
        }
    }

    return NULL;
}

static bool collect_reloc_sites(void)
{
    IMAGE_DATA_DIRECTORY table =
        process_loaded_image()->headers.data_directory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    const uint8_t *bytes = file_bytes_at_rva(table.VirtualAddress, table.Size);

    reloc_sites_len = 0;

    if (bytes == NULL || table.Size == 0) {
        return false;
    }

    for (uint32_t offset = 0; offset + 8 <= table.Size;) {
        uint32_t page;
        uint32_t block_size;

        memcpy(&page, bytes + offset, sizeof(page));
        memcpy(&block_size, bytes + offset + 4, sizeof(block_size));

        if (block_size < 8 || block_size > table.Size - offset) {
            return false;
        }

        for (uint32_t entry = 8; entry + 2 <= block_size; entry += 2) {
            uint16_t value;
            memcpy(&value, bytes + offset + entry, sizeof(value));

            if ((value >> 12) != IMAGE_REL_BASED_HIGHLOW) {
                continue;
            }

            if (reloc_sites_len == RELOC_SITES_CAPACITY) {
                return false;
            }

            reloc_sites[reloc_sites_len] = page + (value & 0x0FFFU);
            reloc_sites_len++;
        }

        offset += block_size;
    }

    return reloc_sites_len != 0;
}

static bool is_reloc_site(uint32_t rva)
{
    for (size_t i = 0; i < reloc_sites_len; i++) {
        if (rva >= reloc_sites[i] && rva < reloc_sites[i] + 4) {
            return true;
        }
    }

    return false;
}

/*
 * The delta is taken from the file's own ImageBase and from where the image
 * ended up, never from the mapped header, whose value is itself under test.
 */
static bool reloc_sites_moved(uint32_t delta)
{
    for (size_t i = 0; i < reloc_sites_len; i++) {
        const uint8_t *file = file_bytes_at_rva(reloc_sites[i], 4);
        uint32_t original;
        uint32_t mapped;

        if (file == NULL) {
            return false;
        }

        memcpy(&original, file, sizeof(original));
        memcpy(&mapped, win32_bytes(process_loaded_image()->image.base + reloc_sites[i]),
               sizeof(mapped));

        if (mapped != original + delta) {
            return false;
        }
    }

    return true;
}

/*
 * The IAT is left out: the resolver rewrote it after relocation, and what it
 * holds is pe.imports' business. Every other byte a section copied from the
 * file must still be the file's unless it is a site. An ABSOLUTE entry taken
 * for a HIGHLOW would change the page start it names, and this is where that
 * shows.
 */
static bool only_reloc_sites_changed(void)
{
    const PeHeaders *headers = &process_loaded_image()->headers;
    IMAGE_DATA_DIRECTORY iat = headers->data_directory[IMAGE_DIRECTORY_ENTRY_IAT];

    for (size_t i = 0; i < headers->sections_len; i++) {
        const PeSection *section = &headers->sections[i];
        uint32_t copied = pe_section_copy_size(section);
        const uint8_t *file = file_bytes_at_rva(section->virtual_address, copied);
        const uint8_t *mapped =
            win32_bytes(process_loaded_image()->image.base + section->virtual_address);

        if (copied != 0 && file == NULL) {
            return false;
        }

        for (uint32_t offset = 0; offset < copied; offset++) {
            uint32_t rva = section->virtual_address + offset;

            if (is_reloc_site(rva) ||
                (rva >= iat.VirtualAddress && rva < iat.VirtualAddress + iat.Size)) {
                continue;
            }

            if (mapped[offset] != file[offset]) {
                return false;
            }
        }
    }

    return true;
}

/*
 * The whole header, not just ImageBase: Windows 95 leaves a moved image's
 * header exactly as the file has it (ADR-036), so any byte of it changing is
 * the loader writing where it should not.
 */
static bool header_matches_file(void)
{
    const void *mapped = win32_bytes(process_loaded_image()->image.base);
    const void *file = phys_to_virt(process_loaded_image()->file.base);

    return memcmp(mapped, file, process_loaded_image()->headers.size_of_headers) == 0;
}

static void run_reloc_checks(const SuiteContext *context)
{
    static const AppCheck reloc_checks[] = {
        {"reloc_code", APP_RELOC_CODE},
        {"reloc_data", APP_RELOC_DATA},
        {"reloc_image_base", APP_RELOC_IMAGE_BASE},
        {"reloc_header", APP_RELOC_HEADER},
        {"reloc_module_handle", APP_RELOC_MODULE_HANDLE},
        {"stack_balance", APP_RELOC_STACK_BALANCE},
    };
    const size_t checks_len = sizeof(reloc_checks) / sizeof(reloc_checks[0]);

    PhysRange stack;

    if (!start_program(context, &stack)) {
        qemu_test_check("image_mapped", false);
        return;
    }

    qemu_test_check("image_mapped", true);

    uint32_t preferred = process_loaded_image()->headers.image_base;
    PhysRange preferred_range = {preferred, process_loaded_image()->headers.size_of_image};
    PhysRange kernel = boot_memory_kernel_range();

    serial_write("DEBUG: pe_preferred_base=");
    serial_write_hex8(preferred);
    serial_putc('\n');
    write_debug_range("pe_image", process_loaded_image()->image);

    qemu_test_check("image_relocated",
                    process_loaded_image()->image.base != preferred &&
                        (process_loaded_image()->image.base & 0xFFFFU) == 0 &&
                        range_set_intersects(&kernel, 1, preferred_range) &&
                        !range_set_intersects(&kernel, 1, process_loaded_image()->image));

    bool sites = collect_reloc_sites();

    serial_write("DEBUG: reloc_sites=");
    serial_write_dec((uint32_t) reloc_sites_len);
    serial_putc('\n');

    qemu_test_check("reloc_applied",
                    sites && reloc_sites_moved(process_loaded_image()->image.base - preferred));
    qemu_test_check("reloc_only_sites", sites && only_reloc_sites_changed());
    qemu_test_check("header_preserved", header_matches_file());
    qemu_test_check("entrypoint_in_image",
                    entry_point_is_in_image() &&
                        process_loaded_image()->entry_point ==
                            process_loaded_image()->image.base +
                                process_loaded_image()->headers.address_of_entry_point);

    if (!run_program(stack)) {
        report_app_checks(reloc_checks, checks_len, 0);
        return;
    }

    report_app_checks(reloc_checks, checks_len, process_exit_code());
}

static uint32_t read_mapped_u32(uint32_t address)
{
    uint32_t value;
    memcpy(&value, win32_bytes(address), sizeof(value));
    return value;
}

/*
 * Where an export should be, found the slow way: a linear walk of the export
 * table the DLL's own image holds, so the check shares nothing with the binary
 * search the loader used.
 */
static bool export_by_scan(const Module *module, const char *name, uint32_t ordinal,
                           uint32_t *address_out)
{
    uint32_t base = module->image.base;
    IMAGE_DATA_DIRECTORY directory = module->headers.data_directory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    uint32_t at = base + directory.VirtualAddress;
    uint32_t ordinal_base = read_mapped_u32(at + PE_EXPORT_BASE_OFFSET);
    uint32_t functions = base + read_mapped_u32(at + PE_EXPORT_ADDRESS_OF_FUNCTIONS_OFFSET);
    uint32_t names = base + read_mapped_u32(at + PE_EXPORT_ADDRESS_OF_NAMES_OFFSET);
    uint32_t ordinals = base + read_mapped_u32(at + PE_EXPORT_ADDRESS_OF_NAME_ORDINALS_OFFSET);
    uint32_t names_len = read_mapped_u32(at + PE_EXPORT_NUMBER_OF_NAMES_OFFSET);
    uint32_t index = ordinal - ordinal_base;

    if (name != NULL) {
        uint32_t i = 0;

        while (i < names_len &&
               strcmp((const char *) win32_bytes(base + read_mapped_u32(names + 4 * i)), name) !=
                   0) {
            i++;
        }

        if (i == names_len) {
            return false;
        }

        uint16_t named;
        memcpy(&named, win32_bytes(ordinals + 2 * i), sizeof(named));
        index = named;
    }

    *address_out = base + read_mapped_u32(functions + 4 * index);

    return true;
}

/*
 * Every IAT slot an image fills from a real DLL holds that DLL's export, as
 * the export table and the image's own lookup table describe it. KERNEL32
 * slots are pe.imports' business.
 */
static bool dll_imports_match(uint32_t base, const PeHeaders *headers)
{
    IMAGE_DATA_DIRECTORY directory = headers->data_directory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    size_t checked = 0;

    for (uint32_t descriptor = base + directory.VirtualAddress;
         read_mapped_u32(descriptor + PE_IMPORT_NAME_OFFSET) != 0;
         descriptor += PE_IMPORT_DESCRIPTOR_SIZE) {
        const char *dll =
            (const char *) win32_bytes(base + read_mapped_u32(descriptor + PE_IMPORT_NAME_OFFSET));
        const Module *module = modules_find(process_modules(), dll);
        uint32_t lookup =
            base + read_mapped_u32(descriptor + PE_IMPORT_ORIGINAL_FIRST_THUNK_OFFSET);
        uint32_t iat = base + read_mapped_u32(descriptor + PE_IMPORT_FIRST_THUNK_OFFSET);

        if (libk_strcasecmp(dll, PE_SUPPORTED_DLL_NAME) == 0) {
            continue;
        }

        if (module == NULL) {
            return false;
        }

        for (uint32_t entry; (entry = read_mapped_u32(lookup)) != 0; lookup += 4, iat += 4) {
            bool by_ordinal = (entry & IMAGE_ORDINAL_FLAG32) != 0;
            const char *name =
                by_ordinal
                    ? NULL
                    : (const char *) win32_bytes(base + entry + PE_IMPORT_BY_NAME_NAME_OFFSET);
            uint32_t expected;

            if (!export_by_scan(module, name, entry & 0xFFFFU, &expected) ||
                read_mapped_u32(iat) != expected) {
                return false;
            }

            checked++;
        }
    }

    return checked != 0;
}

static bool image_is_registered(PhysRange image)
{
    const Region *region = regions_lookup(process_memory(), image.base);

    return region != NULL && region->kind == RegionImage && region->range.base == image.base &&
           region->range.size == image.size;
}

static void write_debug_module(const Module *module)
{
    serial_write("DEBUG: dll ");
    serial_write(module->name);
    serial_putc('=');
    serial_write_hex8(module->image.base);
    serial_putc('-');
    serial_write_hex8(module->image.base + module->image.size);
    serial_putc('\n');
}

static void run_dll_import_checks(const SuiteContext *context)
{
    static const AppCheck dll_checks[] = {
        {"dll_call", APP_DLL_CALL},
        {"dll_ordinal", APP_DLL_ORDINAL},
        {"dll_data", APP_DLL_DATA},
        {"dll_shared_data", APP_DLL_SHARED_DATA},
        {"dll_dependency", APP_DLL_DEPENDENCY},
        {"stack_balance", APP_DLL_STACK_BALANCE},
    };
    const size_t checks_len = sizeof(dll_checks) / sizeof(dll_checks[0]);

    PhysRange stack;

    if (!start_program(context, &stack)) {
        qemu_test_check("dll_loaded", false);
        return;
    }

    const ModuleRegistry *registry = process_modules();
    const Module *liba = modules_find(registry, "LIBA.DLL");
    const Module *libb = modules_find(registry, "LIBB.DLL");

    qemu_test_check("dll_loaded", liba != NULL && libb != NULL && liba->ready && libb->ready &&
                                      liba->pinned && libb->pinned);

    if (liba == NULL || libb == NULL) {
        return;
    }

    write_debug_module(liba);
    write_debug_module(libb);

    /*
     * Shared, not loaded twice: LIBB is held by the program and by LIBA, and
     * it is ready first because LIBA cannot be ready without it.
     */
    qemu_test_check("dll_dependency_loaded", modules_in_order(registry, 0) == libb &&
                                                 modules_in_order(registry, 1) == liba &&
                                                 modules_in_order(registry, 2) == NULL &&
                                                 libb->references == 2 && liba->references == 1);
    qemu_test_check("dll_preferred_base", liba->image.base == liba->headers.image_base &&
                                              libb->image.base == libb->headers.image_base);
    qemu_test_check(
        "dll_imports_resolved",
        dll_imports_match(process_loaded_image()->image.base, &process_loaded_image()->headers) &&
            dll_imports_match(liba->image.base, &liba->headers));
    qemu_test_check("dll_image_registered",
                    image_is_registered(liba->image) && image_is_registered(libb->image));

    run_loaded_application(stack, dll_checks, checks_len);
}

/*
 * The program sees the attaches; only the kernel can see that every DLL was
 * detached again once the process ended, the ones without a letter to write
 * included.
 */
static void run_dll_attach_checks(const SuiteContext *context)
{
    static const AppCheck attach_checks[] = {
        {"attach_once", APP_ATTACH_ONCE},
        {"attach_order", APP_ATTACH_ORDER},
        {"attach_reserved", APP_ATTACH_RESERVED},
        {"attach_instance", APP_ATTACH_INSTANCE},
        {"stack_balance", APP_ATTACH_STACK_BALANCE},
    };
    const size_t checks_len = sizeof(attach_checks) / sizeof(attach_checks[0]);

    PhysRange stack;

    if (!start_program(context, &stack)) {
        report_app_checks(attach_checks, checks_len, 0);
        return;
    }

    run_loaded_application(stack, attach_checks, checks_len);

    const ModuleRegistry *registry = process_modules();
    size_t modules_len = 0;
    bool detached = true;

    for (const Module *module; (module = modules_in_order(registry, modules_len)) != NULL;
         modules_len++) {
        detached = detached && !module->attached;
    }

    qemu_test_check("dll_detached", detached && modules_len == 2);
}

typedef struct
{
    const char *dll;
    const char *name;
} ImportName;

static const ImportName *import_name_find(const ImportName *names, size_t count, const char *dll,
                                          const char *name)
{
    for (size_t index = 0; index < count; index++) {
        if (libk_strcasecmp(names[index].dll, dll) == 0 && strcmp(names[index].name, name) == 0) {
            return &names[index];
        }
    }

    return NULL;
}

/*
 * import_set_matches for a program that imports from more than KERNEL32. Every
 * name the image lists is reported and held to the suite's own list, each
 * exactly once. A KERNEL32 slot has to hold that name's thunk and a DLL's
 * slot that DLL's export, found by a linear walk of its table, and no two
 * slots may hold the same address.
 */
static bool program_imports_match(const ImportName *names, size_t count)
{
    IMAGE_DATA_DIRECTORY directory =
        process_loaded_image()->headers.data_directory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    uint32_t addresses[IMPORT_SET_CAPACITY];
    bool seen[IMPORT_SET_CAPACITY] = {false};
    size_t found = 0;
    bool matches = count <= IMPORT_SET_CAPACITY && directory.VirtualAddress != 0;

    for (uint32_t descriptor = directory.VirtualAddress;
         matches && image_u32(descriptor + PE_IMPORT_NAME_OFFSET) != 0;
         descriptor += PE_IMPORT_DESCRIPTOR_SIZE) {
        const char *dll = image_text(image_u32(descriptor + PE_IMPORT_NAME_OFFSET));
        const Module *module = modules_find(process_modules(), dll);
        bool from_kernel32 = libk_strcasecmp(dll, PE_SUPPORTED_DLL_NAME) == 0;
        uint32_t lookup = image_u32(descriptor + PE_IMPORT_ORIGINAL_FIRST_THUNK_OFFSET);
        uint32_t iat = image_u32(descriptor + PE_IMPORT_FIRST_THUNK_OFFSET);

        for (uint32_t slot = 0; lookup != 0 && image_u32(lookup + slot * PE_THUNK_SIZE) != 0;
             slot++) {
            uint32_t entry = image_u32(lookup + slot * PE_THUNK_SIZE);

            if ((entry & IMAGE_ORDINAL_FLAG32) != 0) {
                return false;
            }

            const char *name = image_text(entry + PE_IMPORT_BY_NAME_NAME_OFFSET);
            const ImportName *listed = import_name_find(names, count, dll, name);
            uint32_t address = image_u32(iat + slot * PE_THUNK_SIZE);
            uint32_t expected = 0;

            serial_write("IMPORT: ");
            serial_write(listed != NULL ? listed->dll : dll);
            serial_putc('!');
            serial_write_line(name);

            bool placed = from_kernel32
                              ? k32_thunk_of(name, &expected) && address == expected
                              : module != NULL && export_by_scan(module, name, 0, &expected) &&
                                    address == expected;
            size_t index = listed != NULL ? (size_t) (listed - names) : count;

            if (index == count || seen[index] || !placed) {
                matches = false;
                continue;
            }

            for (size_t other = 0; other < count; other++) {
                matches = matches && !(seen[other] && addresses[other] == address);
            }

            seen[index] = true;
            addresses[index] = address;
            found++;
        }
    }

    return matches && found == count;
}

/*
 * D13RELO links both of its DLLs at 0x10000000. The first one imported gets
 * that base, the second has to move, and its header still says 0x10000000
 * afterwards, which is what Windows 95 was measured doing (ADR-036).
 */
static bool second_dll_relocated(void)
{
    const Module *first = modules_find(process_modules(), "D13LIBA.DLL");
    const Module *second = modules_find(process_modules(), "D13LIBB.DLL");

    if (first == NULL || second == NULL) {
        return false;
    }

    write_debug_module(first);
    write_debug_module(second);

    uint32_t field = second->headers.pe_header_offset + PE_SIGNATURE_SIZE + PE_FILE_HEADER_SIZE +
                     PE_OPT_IMAGE_BASE_OFFSET;
    uint32_t header_base = read_mapped_u32(second->image.base + field);

    return first->image.base == DLL_PREFERRED_BASE && second->image.base != DLL_PREFERRED_BASE &&
           (second->image.base & (ALLOCATION_GRANULARITY - 1)) == 0 &&
           header_base == DLL_PREFERRED_BASE && image_is_registered(second->image);
}

/*
 * M18 with the programs Visual C++ 2.0 linked inside Windows 95 (ADR-038). They
 * check themselves and print the verdict as a W95T line, which the test
 * asserts, and exit 0 on a pass. The kernel checks what they cannot see: the
 * import table before entry, and the stack and exit status after it.
 */
static void run_vc2_dll_checks(const SuiteContext *context, const ImportName *imports,
                               size_t imports_len, bool (*before_entry)(void))
{
    PhysRange stack;

    if (!start_program(context, &stack)) {
        qemu_test_check("dll_import_set", false);
        return;
    }

    qemu_test_check("dll_import_set", program_imports_match(imports, imports_len));

    if (before_entry != NULL) {
        qemu_test_check("dll_relocated", before_entry());
    }

    if (!run_program(stack)) {
        qemu_test_check("exit_code", false);
        return;
    }

    qemu_test_check("exit_code", process_exit_code() == 0);
}

/* The import tables as the preserved programs list them, one per line. */
/* clang-format off */
static const ImportName vc2_implicit_imports[] = {
    {"D01LIB.DLL", "D01Add"},
    {PE_SUPPORTED_DLL_NAME, "WriteFile"},
    {PE_SUPPORTED_DLL_NAME, "GetStdHandle"},
    {PE_SUPPORTED_DLL_NAME, "ExitProcess"},
};

static const ImportName vc2_data_imports[] = {
    {"D05LIB.DLL", "D05Value"},
    {PE_SUPPORTED_DLL_NAME, "WriteFile"},
    {PE_SUPPORTED_DLL_NAME, "GetStdHandle"},
    {PE_SUPPORTED_DLL_NAME, "ExitProcess"},
};

static const ImportName vc2_relocated_imports[] = {
    {"D13LIBA.DLL", "D13ATag"},
    {"D13LIBA.DLL", "D13ABase"},
    {"D13LIBA.DLL", "D13ACounter"},
    {"D13LIBB.DLL", "D13BTag"},
    {"D13LIBB.DLL", "D13BCounter"},
    {"D13LIBB.DLL", "D13BBase"},
    {PE_SUPPORTED_DLL_NAME, "WriteFile"},
    {PE_SUPPORTED_DLL_NAME, "GetStdHandle"},
    {PE_SUPPORTED_DLL_NAME, "ExitProcess"},
};
/* clang-format on */

/* D02LOAD and D06ATCH load their DLL themselves, so KERNEL32 is all they import. */
/* clang-format off */
static const ImportName vc2_explicit_imports[] = {
    {PE_SUPPORTED_DLL_NAME, "GetProcAddress"},
    {PE_SUPPORTED_DLL_NAME, "LoadLibraryA"},
    {PE_SUPPORTED_DLL_NAME, "ExitProcess"},
    {PE_SUPPORTED_DLL_NAME, "WriteFile"},
    {PE_SUPPORTED_DLL_NAME, "GetStdHandle"},
    {PE_SUPPORTED_DLL_NAME, "FreeLibrary"},
};
/* clang-format on */

#define IMPORTS_LEN(list) (sizeof(list) / sizeof((list)[0]))

/*
 * Both programs free what they loaded, so once they have exited nothing may be
 * left of it: no module, no image in the address space, and nothing mapped at
 * its preferred base.
 */
static void run_vc2_explicit_checks(const SuiteContext *context)
{
    run_vc2_dll_checks(context, vc2_explicit_imports, IMPORTS_LEN(vc2_explicit_imports), NULL);

    check_memory_returned(context);

    qemu_test_check("dll_unloaded",
                    modules_in_order(process_modules(), 0) == NULL &&
                        regions_lookup(process_memory(), DLL_PREFERRED_BASE) == NULL &&
                        !vm_lookup(process_space(), DLL_PREFERRED_BASE, NULL, NULL));
}

/* LIBA and LIBB have no entry point, so nothing is ever called. */
static bool no_entry_call(const Module *module, uint32_t reason)
{
    (void) module;
    (void) reason;

    return true;
}

/*
 * Code and initialised data only: the import writes change the IAT, which is
 * the point of them, so the section holding it no longer matches its file.
 */
static bool image_matches_file(void)
{
    const PeSection *text = pe_find_section(&process_loaded_image()->headers, ".text");
    const PeSection *data = pe_find_section(&process_loaded_image()->headers, ".data");

    return text != NULL && data != NULL && section_matches_file(text) && section_matches_file(data);
}

/*
 * The TG9 acceptance for boot objects: a DLL and the program can each be
 * loaded from the same object again and again, and every time they are gone
 * again, all the memory they took is back and the object is as it was.
 * LIBA brings LIBB in with it, so a dependency is loaded from its object too.
 */
static void run_object_reuse_checks(const SuiteContext *context)
{
    PhysAllocator *allocator = context->allocator;

    if (!prepare_modules(context, NULL)) {
        qemu_test_check("dll_same_base", false);
        return;
    }

    ModuleRegistry *registry = process_modules();

    PhysSnapshot baseline = phys_snapshot(allocator);
    uint32_t first_handle = 0;
    bool same_base = true;
    bool both_loaded = true;
    bool returned = true;

    report_phys("baseline", baseline);

    for (int cycle = 0; cycle < REUSE_CYCLES; cycle++) {
        uint32_t handle = 0;

        if (modules_load_library(registry, "LIBA.DLL", false, no_entry_call, &handle) != PeOk) {
            same_base = false;
            break;
        }

        if (cycle == 0) {
            first_handle = handle;
            write_debug_module(modules_find(registry, "LIBA.DLL"));
        }

        same_base = same_base && handle == first_handle;
        both_loaded = both_loaded && modules_find(registry, "LIBA.DLL") != NULL &&
                      modules_find(registry, "LIBB.DLL") != NULL;

        modules_free(registry, handle, no_entry_call);

        returned = returned && modules_in_order(registry, 0) == NULL &&
                   phys_snapshot_equal(phys_snapshot(allocator), baseline);
    }

    qemu_test_check("dll_same_base", same_base && first_handle != 0);
    qemu_test_check("dll_dependency_reloaded", same_base && both_loaded);
    qemu_test_check("dll_cycle_returns_memory", same_base && returned);

    const BootObject *application = boot_objects_application(context->catalog);
    uint32_t first_base = 0;
    bool reloaded = application != NULL;

    for (int cycle = 0; reloaded && cycle < REUSE_CYCLES; cycle++) {
        reloaded =
            app_load_image(process_address_space(), application->bytes, modules_resolve_import,
                           registry, process_loaded_image(), process_import_summary()) == PeOk;

        if (!reloaded) {
            break;
        }

        if (cycle == 0) {
            first_base = process_loaded_image()->image.base;
        }

        reloaded = process_loaded_image()->image.base == first_base && image_matches_file();

        app_unmap_library(process_address_space(), process_loaded_image()->image);

        reloaded = reloaded && phys_snapshot_equal(phys_snapshot(allocator), baseline);
    }

    qemu_test_check("exe_reloaded", reloaded);
    qemu_test_check("boot_objects_intact", boot_objects_intact(context->catalog));
}

/* Where TSTRUN starts every probe on the guest, and where a probe on a drive starts. */
#define W95T_START_DIRECTORY "C:\\W95T"

/*
 * Page 0 is any program's to read on Windows 95, and what a probe finds there
 * is the machine's interrupt table: these are its bytes from address 1 on, as
 * a probe that printed what it took for a rectangle there showed them
 * (Q113RGNM, Q113RGNC).
 */
#define PAGE_ZERO_KNOWN_AT 1U

static bool give_page_zero(void)
{
    static const uint8_t known[] = {0x0F, 0xC9, 0x00, 0x65, 0x04, 0x70, 0x00, 0x16,
                                    0x00, 0xD5, 0x08, 0x65, 0x04, 0x70, 0x00, 0x65};
    Win32Process *process = process_current();
    Vm86Low *low = process_vm86_low(process);

    if (vm86_low_give(process_vm_space(process), low) != 0) {
        return false;
    }

    uint8_t *page = phys_to_virt(low->memory.base);

    memcpy(page + PAGE_ZERO_KNOWN_AT, known, sizeof(known));

    return true;
}

/*
 * The only verdicts here are the ones the program cannot give: that it ended by
 * exiting rather than being stopped, and that running it left every boot
 * object as it was. Free memory is reported either side of the run; a C
 * runtime keeps its heap until the process is torn down, so the verdict on it
 * comes once the address space is gone (finish_program).
 *
 * A boot that carries a start list carries drive C: (forever95_add_w95t_test's
 * DISK), or the network (its NETWORK): the servers start first, as the runtime
 * kernel starts them, and with a drive the probe starts in C:\W95T.
 * finish_program ends the servers with the program, so space_destroyed holds
 * the whole run to the memory there was before either, as run_volume_checks
 * does.
 */
static void run_w95t_checks(const SuiteContext *context, bool page_zero)
{
    PhysRange stack;
    PhysSnapshot before = phys_snapshot(context->allocator);
    bool served = boot_objects_find(context->catalog, START_LIST_MODULE_NAME) != NULL;
    bool drive = served && boot_objects_find(context->catalog, "fat.elf") != NULL;

    if (served) {
        ComponentBootReport report;
        component_boot_result_t list = suite_start_components(context, &report);

        if (drive) {
            qemu_test_check("volume_offered", list == ComponentBootStarted && volume_ready('C'));
        }
        if (boot_objects_find(context->catalog, "tcpip.elf") != NULL) {
            qemu_test_check("network_offered",
                            list == ComponentBootStarted && net_client_offered());
        }
    }

    bool started = start_program(context, &stack);

    if (served) {
        space_baseline = before;
    }

    if (!started) {
        qemu_test_check("process_exited", false);
        return;
    }

    if (drive) {
        process_start_in_directory(process_current(), W95T_START_DIRECTORY);
    }
    if (page_zero) {
        qemu_test_check("page_zero_given", give_page_zero());
    }

    report_phys("before_entry", program_ready_memory);

    qemu_test_check("process_exited", run_program(stack));

    report_phys("after_exit", phys_snapshot(context->allocator));
    report_kernel_stacks();
    qemu_test_check("boot_objects_intact", boot_objects_intact(context->catalog));
}

/* Where everything a run placed ended up, to hold every later run to. */
#define PLACEMENT_MODULES 32U

typedef struct
{
    uint32_t image;
    uint32_t modules[PLACEMENT_MODULES];
    size_t modules_len;
} Placement;

static Placement placement_of_run(void)
{
    Placement placement;
    const Module *module;

    memset(&placement, 0, sizeof(placement));
    placement.image = process_loaded_image()->image.base;

    while (placement.modules_len < PLACEMENT_MODULES &&
           (module = modules_in_order(process_modules(), placement.modules_len)) != NULL) {
        placement.modules[placement.modules_len] = module->image.base;
        placement.modules_len++;
    }

    return placement;
}

static bool placement_equal(const Placement *a, const Placement *b)
{
    return a->image == b->image && a->modules_len == b->modules_len &&
           memcmp(a->modules, b->modules, a->modules_len * sizeof(a->modules[0])) == 0;
}

/*
 * TG11's acceptance: the same preserved program run again and again, each time
 * in an address space created for it and destroyed after it, with no frame
 * lost across the runs. Every run starts from the boot objects, which nothing
 * writes, so the program's data is as fresh the third time as the first
 * (ADR-048, ADR-054).
 */
static void run_repeat_checks(const SuiteContext *context)
{
    static Placement first_placement;
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    uint32_t first_exit = 0;
    bool exited = true;
    bool same_exit = true;
    bool same_placement = true;
    bool own_space = true;
    bool returned = true;
    bool fresh_threads = true;
    bool fresh_pids = true;
    uint32_t last_tid = 0;
    uint32_t last_pid = 0;

    report_phys("before_first_run", baseline);

    for (int cycle = 1; cycle <= PROCESS_REPEAT_CYCLES; cycle++) {
        PhysRange stack;

        if (!start_program(context, &stack)) {
            exited = false;
            break;
        }

        Placement placement = placement_of_run();
        const Thread *thread = thread_current();
        uint32_t tid = thread->tid;
        uint32_t block = thread->tib;
        uint32_t pid = process_id(process_current());
        bool ran = run_program(stack);

        serial_write("PROCESS_RUN: cycle=");
        serial_write_dec((uint32_t) cycle);
        serial_write(" exit=");
        serial_write_dec(process_exit_code());
        serial_write(" image=");
        serial_write_hex8(placement.image);
        serial_write(" cr3=");
        serial_write_hex8(process_space()->directory);
        serial_write(" tid=");
        serial_write_dec(tid);
        serial_write(" tib=");
        serial_write_hex8(block);
        serial_write(" pid=");
        serial_write_dec(pid);
        serial_putc('\n');

        /* A new process every time, which no PID an earlier run had names. */
        fresh_pids = fresh_pids && pid > last_pid;
        last_pid = pid;

        /*
         * A new primary thread every time: a TID none of the earlier runs had,
         * at the same block address, since each space starts empty.
         */
        fresh_threads = fresh_threads && tid > last_tid && block == THREAD_TIB_AREA_BASE;
        last_tid = tid;

        if (cycle == 1) {
            first_exit = process_exit_code();
            first_placement = placement;
        }

        exited = exited && ran;
        same_exit = same_exit && process_exit_code() == first_exit;
        same_placement = same_placement && placement_equal(&placement, &first_placement);
        own_space = own_space && program_space_loaded;

        size_t left_mapped = reap_program();
        PhysSnapshot after = phys_snapshot(context->allocator);

        report_phys("after_run", after);
        returned = returned && left_mapped == 0 && phys_snapshot_equal(after, baseline) &&
                   cpu_read_cr3() == paging_kernel_space()->directory;
    }

    qemu_test_check("repeat_exited", exited);
    qemu_test_check("repeat_same_exit", exited && same_exit);
    qemu_test_check("repeat_same_placement", exited && same_placement);
    qemu_test_check("repeat_own_space", exited && own_space);
    qemu_test_check("repeat_frames", exited && returned);
    qemu_test_check("repeat_threads", exited && fresh_threads);
    qemu_test_check("repeat_distinct_pids", exited && fresh_pids);
    qemu_test_check("boot_objects_intact", boot_objects_intact(context->catalog));
}

/*
 * TG14: a program that faults in ring 3 ends, and only it. Its space is
 * reclaimed like any other's, to the byte, and a second program then loads
 * and runs to its own exit in the same boot.
 */
static void run_fault_then_run_checks(const SuiteContext *context)
{
    const BootObject *next = boot_objects_find(context->catalog, NEXT_PROGRAM_NAME);
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    PhysRange stack;

    qemu_test_check("next_program_found", next != NULL);

    bool faulted =
        start_program(context, &stack) && !run_program(stack) && program_outcome == ProcessFaulted;

    qemu_test_check("first_faulted", faulted);

    uint32_t tid = thread_current() != NULL ? thread_current()->tid : 0;
    uint32_t pid = process_current() != NULL ? process_id(process_current()) : 0;
    size_t left_mapped = reap_program();
    PhysSnapshot after = phys_snapshot(context->allocator);

    report_phys("after_fault", after);
    qemu_test_check("fault_reclaimed", left_mapped == 0 && phys_snapshot_equal(after, baseline) &&
                                           tid != 0 && thread_find(tid) == NULL &&
                                           cpu_read_cr3() == paging_kernel_space()->directory);

#ifdef CONFIG_GUI
    /* A faulted program's windows, classes and queues went with it, unasked. */
    qemu_test_check("fault_gui_released", gui_nothing_live());
#endif

    if (next == NULL) {
        return;
    }

    bool started = start_program_object(context, next, &stack);

    qemu_test_check("next_new_pid", started && pid != 0 && process_id(process_current()) > pid &&
                                        process_count() == 1);

    bool exited = started && run_program(stack);

    qemu_test_check("good_after_fault", exited && program_outcome == ProcessExited);
}

/*
 * A program that is not in the catalog makes no process: nothing is taken
 * from the pool, and no memory.
 */
static bool is_missing_spawn_refused(const SuiteContext *context)
{
    PhysSnapshot before = phys_snapshot(context->allocator);
    Win32Process *process = NULL;
    pe_error_t error = PeOk;

    process_spawn_error_t spawned = process_spawn_boot_object(
        context->catalog, context->allocator, MISSING_PROGRAM_NAME, NULL, &process, &error);

    return spawned == ProcessSpawnNotFound && process == NULL && programs_count() == 0 &&
           process_current() == NULL &&
           phys_snapshot_equal(phys_snapshot(context->allocator), before);
}

/*
 * The runs are the spec's A/B/A. Each is a new process: a PID none of the
 * earlier ones had, a directory of its own loaded while it runs, and the only
 * process there is, since the one before it was reaped. After each reap free
 * memory is exactly what it was before the first spawn, and A's second run
 * ends as its first did, placed where its first was. A program that faults
 * counts as ending, which is what "a fault does not prevent later process
 * creation" asks of the one after it.
 */
static void run_sequence_checks(const SuiteContext *context)
{
    static const char *const names[PROCESS_SEQUENCE_RUNS] = {
        BOOT_APPLICATION_MODULE_NAME, NEXT_PROGRAM_NAME, BOOT_APPLICATION_MODULE_NAME};
    static Placement placements[PROCESS_SEQUENCE_RUNS];
    process_outcome_t outcomes[PROCESS_SEQUENCE_RUNS];
    uint32_t exit_codes[PROCESS_SEQUENCE_RUNS];
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    bool spawned_all = true;
    bool fresh_pids = true;
    bool private_roots = true;
    bool returned = true;
    uint32_t last_pid = 0;

    qemu_test_check("spawn_missing_refused", is_missing_spawn_refused(context));

    for (int run = 0; run < PROCESS_SEQUENCE_RUNS; run++) {
        Win32Process *process;
        pe_error_t error = PeOk;

        process_spawn_error_t spawned = process_spawn_boot_object(
            context->catalog, context->allocator, names[run], NULL, &process, &error);

        if (spawned == ProcessSpawnOk || spawned == ProcessSpawnLoadFailed) {
            inspect(process);
        }

        if (spawned != ProcessSpawnOk) {
            if (spawned == ProcessSpawnLoadFailed) {
                process_report_load_error(process_current(), error);
                reap_program();
            }
            spawned_all = false;
            break;
        }

        uint32_t pid = process_id(process);
        uint32_t root = process_space()->directory;
        Thread *thread = process_primary_thread(process);
        PhysRange stack = {thread->stack_base, thread->stack_size};

        private_roots = private_roots && process_count() == 1 &&
                        root != paging_kernel_space()->directory && cpu_read_cr3() == root;
        fresh_pids = fresh_pids && pid > last_pid;
        last_pid = pid;

        placements[run] = placement_of_run();
        run_program(stack);
        outcomes[run] = program_outcome;
        exit_codes[run] = process_exit_code();

        private_roots = private_roots && program_space_loaded;

        serial_write("PROCESS_RUN: pid=");
        serial_write_dec(pid);
        serial_write(" name=");
        serial_write(names[run]);
        serial_write(" exit=");
        serial_write_hex8(exit_codes[run]);
        serial_write(" image=");
        serial_write_hex8(placements[run].image);
        serial_write(" cr3=");
        serial_write_hex8(root);
        serial_putc('\n');

        size_t left_mapped = reap_program();
        PhysSnapshot after = phys_snapshot(context->allocator);

        report_phys("after_reap", after);
        returned = returned && left_mapped == 0 && phys_snapshot_equal(after, baseline) &&
                   programs_count() == 0 && cpu_read_cr3() == paging_kernel_space()->directory;
    }

    bool ended = spawned_all;

    for (int run = 0; ended && run < PROCESS_SEQUENCE_RUNS; run++) {
        ended = outcomes[run] == ProcessExited || outcomes[run] == ProcessFaulted;
    }

    qemu_test_check("sequence_ended", ended);
    qemu_test_check("sequence_distinct_pids", spawned_all && fresh_pids);
    qemu_test_check("sequence_private_root", spawned_all && private_roots);
    qemu_test_check("sequence_frames", spawned_all && returned);
    qemu_test_check("sequence_same_again", ended && outcomes[2] == outcomes[0] &&
                                               exit_codes[2] == exit_codes[0] &&
                                               placement_equal(&placements[2], &placements[0]));
    qemu_test_check("boot_objects_intact", boot_objects_intact(context->catalog));
}

/*
 * The programs the suites that finish.line reuses run: APP.EXE and NEXT.EXE,
 * except while finish.line points them at modules of its own, so that one
 * boot can run every one of those suites in turn (AVMCCS-A005: the suites
 * take no context beyond the catalog they already have).
 */
static const char *first_program = BOOT_APPLICATION_MODULE_NAME;
static const char *second_program = NEXT_PROGRAM_NAME;

/*
 * A process for a named program, ready to start; a load that fails is
 * reported and its process reaped.
 */
static Win32Process *spawn_named(const SuiteContext *context, const char *name)
{
    Win32Process *process;
    pe_error_t error = PeOk;

    process_spawn_error_t spawned = process_spawn_boot_object(context->catalog, context->allocator,
                                                              name, NULL, &process, &error);

    if (spawned == ProcessSpawnOk || spawned == ProcessSpawnLoadFailed) {
        inspect(process);
    }

    if (spawned == ProcessSpawnLoadFailed) {
        process_report_load_error(process_current(), error);
        process_reap(process);
    }

    return spawned == ProcessSpawnOk ? process : NULL;
}

/*
 * The first word of a process's isolation page, read through its own tables
 * and without loading them, so that only a resume can have loaded them.
 */
static bool isolation_word(const Win32Process *process, uint32_t *word_out)
{
    const VmSpace *space = process_space_of(process);

    return space != NULL &&
           user_copy_from(space, word_out, APP_ISOLATION_ADDRESS, sizeof(*word_out));
}

/*
 * Resumes a parked process for one more round. While it is parked its page
 * has to hold its own sentinel, read by the kernel through its own tables.
 */
static bool isolation_step(Win32Process *process, uint32_t sentinel, process_outcome_t *outcome,
                           bool *same_va)
{
    uint32_t word;

    *same_va = *same_va && isolation_word(process, &word) && word == sentinel;
    *outcome = process_resume(process);

    return *outcome == ProcessParked;
}

/*
 * A process being built has a thread, its primary, which thread_current
 * names, and its directory is the loaded one. It is still not the current
 * process: that thread has not run, and the controller that built it is not
 * a thread (ADR-064). The same holds while another process's thread is
 * parked, which is what used to make the two disagree.
 */
static void check_no_current_process(const char *check, Win32Process *built)
{
    inspect(NULL);

    qemu_test_check(check, built != NULL && process_current() == NULL &&
                               thread_current() == process_primary_thread(built) &&
                               execution_context_loaded() == built);

    inspect(built);
}

/*
 * A (APP.EXE) runs to its first park and B (NEXT.EXE) is spawned and run to
 * its own while A is still alive. Then the controller resumes them in turn
 * until both have exited. Every park returns to the controller, every resume
 * goes back into the process's own space, and each program sees only its own
 * page, count and DLL instance.
 */
static void run_isolation_checks(const SuiteContext *context)
{
    static const AppCheck isolation_checks[] = {
        {"isolation_allocated", APP_ISOLATION_ALLOCATED},
        {"isolation_sentinel", APP_ISOLATION_SENTINEL},
        {"isolation_count", APP_ISOLATION_COUNT},
        {"isolation_registers", APP_ISOLATION_REGISTERS},
        {"isolation_dll_instance", APP_ISOLATION_DLL_INSTANCE},
    };
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *first;
    Win32Process *second;
    process_outcome_t first_outcome = ProcessFailed;
    process_outcome_t second_outcome = ProcessFailed;
    uint32_t parks = 0;
    bool same_va = true;

    syscall_allow_yield(true);

    first = spawn_named(context, first_program);
    check_no_current_process("ownership_spawned", first);
    if (first != NULL) {
        first_outcome = process_start(first);
        parks += first_outcome == ProcessParked ? 1 : 0;
    }

    second = first != NULL ? spawn_named(context, second_program) : NULL;
    check_no_current_process("ownership_beside_parked", second);
    if (second != NULL) {
        second_outcome = process_start(second);
        parks += second_outcome == ProcessParked ? 1 : 0;
    }

    bool both = first != NULL && second != NULL;
    bool two_live = both && first_outcome == ProcessParked && second_outcome == ProcessParked &&
                    process_count() == 2 && process_id(first) != process_id(second);

    if (two_live) {
        uint32_t root_first = process_space_of(first)->directory;
        uint32_t root_second = process_space_of(second)->directory;

        serial_write("DEBUG: isolation pid=");
        serial_write_dec(process_id(first));
        serial_write(" cr3=");
        serial_write_hex8(root_first);
        serial_write(" pid=");
        serial_write_dec(process_id(second));
        serial_write(" cr3=");
        serial_write_hex8(root_second);
        serial_putc('\n');

        two_live = root_first != root_second && root_first != paging_kernel_space()->directory &&
                   root_second != paging_kernel_space()->directory;
    }

    qemu_test_check("isolation_two_live", two_live);

    while (both && (first_outcome == ProcessParked || second_outcome == ProcessParked)) {
        if (first_outcome == ProcessParked &&
            isolation_step(first, SENTINEL_FIRST, &first_outcome, &same_va)) {
            parks++;
        }
        if (second_outcome == ProcessParked &&
            isolation_step(second, SENTINEL_SECOND, &second_outcome, &same_va)) {
            parks++;
        }
    }

    syscall_allow_yield(false);

    serial_write("DEBUG: isolation parks=");
    serial_write_dec(parks);
    serial_putc('\n');

    qemu_test_check("isolation_same_va", both && same_va);
    qemu_test_check("isolation_resumed", both && first_outcome == ProcessExited &&
                                             second_outcome == ProcessExited &&
                                             parks == 2 * APP_ISOLATION_ROUNDS);

    Win32Process *processes[] = {first, second};

    for (size_t i = 0; i < 2; i++) {
        if (processes[i] == NULL) {
            report_app_checks(isolation_checks,
                              sizeof(isolation_checks) / sizeof(isolation_checks[0]), 0);
            continue;
        }

        inspect(processes[i]);
        report_app_checks(isolation_checks, sizeof(isolation_checks) / sizeof(isolation_checks[0]),
                          process_exit_code());
    }

    size_t left_mapped = 0;

    for (size_t i = 0; i < 2; i++) {
        if (processes[i] != NULL) {
            left_mapped += process_reap(processes[i]);
        }
    }

    PhysSnapshot after = phys_snapshot(context->allocator);

    report_phys("after_reap", after);
    qemu_test_check("isolation_frames", left_mapped == 0 && programs_count() == 0 &&
                                            phys_snapshot_equal(after, baseline) &&
                                            cpu_read_cr3() == paging_kernel_space()->directory);
}

/*
 * Two processes share one named mapping (C1): the first makes it and parks,
 * the second opens it and parks, then each is resumed to its end. Each finds
 * the other's words at its own view's address, and once both are reaped the
 * mapping, its pages and its place in the window are gone.
 */
static void run_mapping_shared_checks(const SuiteContext *context)
{
    static const AppCheck mapshare_checks[] = {
        {"mapshare_mapped", APP_MAPSHARE_MAPPED},
        {"mapshare_seen", APP_MAPSHARE_SEEN},
        {"mapshare_same_place", APP_MAPSHARE_SAME_PLACE},
        {"mapshare_released", APP_MAPSHARE_RELEASED},
    };
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    process_outcome_t first_outcome = ProcessFailed;
    process_outcome_t second_outcome = ProcessFailed;

    syscall_allow_yield(true);

    Win32Process *first = spawn_named(context, first_program);

    if (first != NULL) {
        first_outcome = process_start(first);
    }

    Win32Process *second = first != NULL ? spawn_named(context, second_program) : NULL;

    if (second != NULL) {
        second_outcome = process_start(second);
    }

    bool both_parked = first_outcome == ProcessParked && second_outcome == ProcessParked;

    qemu_test_check("mapshare_two_live", both_parked && process_count() == 2 &&
                                             shared_objects_live(shared_objects_machine()) == 1);

    if (both_parked) {
        first_outcome = process_resume(first);
        second_outcome = process_resume(second);
    }

    syscall_allow_yield(false);

    qemu_test_check("mapshare_ended",
                    first_outcome == ProcessExited && second_outcome == ProcessExited);

    Win32Process *processes[] = {first, second};
    size_t left_mapped = 0;

    for (size_t i = 0; i < 2; i++) {
        uint32_t code = 0;

        if (processes[i] != NULL) {
            inspect(processes[i]);
            code = process_exit_code();
        }

        report_app_checks(mapshare_checks, sizeof(mapshare_checks) / sizeof(mapshare_checks[0]),
                          code);
    }

    for (size_t i = 0; i < 2; i++) {
        if (processes[i] != NULL) {
            left_mapped += process_reap(processes[i]);
        }
    }

    PhysSnapshot after = phys_snapshot(context->allocator);

    report_phys("after_reap", after);
    qemu_test_check("mapshare_frames", left_mapped == 0 && programs_count() == 0 &&
                                           phys_snapshot_equal(after, baseline) &&
                                           shared_objects_live(shared_objects_machine()) == 0 &&
                                           shared_views_live(shared_views_machine()) == 0);
}

/* Where the program's exported worker is, found the way GetProcAddress would. */
static bool find_worker(Win32Process *process, uint32_t *start_out)
{
    inspect(process);

    const LoadedImage *image = process_loaded_image();
    const void *base = (const void *) (uintptr_t) image->image.base;
    PeExports exports;
    uint32_t rva;

    if (pe_exports_read(image->headers.data_directory[IMAGE_DIRECTORY_ENTRY_EXPORT], base,
                        image->image.size, &exports) != PeOk ||
        pe_exports_find_name(&exports, base, SCHED_WORKER_EXPORT, &rva) != PeExportFound) {
        return false;
    }

    *start_out = image->image.base + rva;

    return true;
}

/*
 * A program with a worker thread next to its primary one, both queued, the
 * primary first. Nothing of either has run.
 */
static Win32Process *spawn_pair(const SuiteContext *context, const char *name, Thread **worker_out)
{
    Win32Process *process = spawn_named(context, name);
    uint32_t start;

    if (process == NULL) {
        return NULL;
    }

    if (!find_worker(process, &start) ||
        process_create_thread(process, THREAD_STACK_SIZE, start, APP_SCHED_WORKER_ARGUMENT,
                              worker_out) != ThreadOk) {
        process_reap(process);
        return NULL;
    }

    process_queue(process);
    scheduler_add(*worker_out);

    return process;
}

/* The most threads a trace's replay follows. */
#define REPLAY_THREADS 16U

/* Takes @p tid out of @p list wherever it is; false when it is not there. */
static bool replay_take(uint32_t *list, size_t *len, uint32_t tid)
{
    for (size_t i = 0; i < *len; i++) {
        if (list[i] == tid) {
            for (size_t j = i; j + 1 < *len; j++) {
                list[j] = list[j + 1];
            }
            (*len)--;
            return true;
        }
    }

    return false;
}

/*
 * Whether every switch in the trace went where the run queue says, the queue
 * replayed from each switch's cause: the controller queued `order`, first to
 * last; a yield and either preemption put the running thread at the back and
 * took the head; a leave took the head; a thread that found the kernel lock
 * held went to its holder, pulled out of the queue, and is back, handed the
 * lock at the queue's front, the next time it runs (ADR-350). A thread that
 * left and runs again was woken behind whatever was queued, so its turn is
 * taken on trust. Only the most recent SCHEDULER_TRACE_LEN switches are kept,
 * and a test that looks at the order never makes more.
 */
static bool trace_is_round_robin(const SchedulerStats *stats, const uint32_t *order,
                                 size_t order_len)
{
    uint32_t queue[REPLAY_THREADS];
    uint32_t waiting[REPLAY_THREADS];
    uint32_t left[REPLAY_THREADS];
    size_t queued = 0;
    size_t waiters = 0;
    size_t gone = 0;
    uint32_t running = 0;

    if (stats->switches == 0 || stats->switches > SCHEDULER_TRACE_LEN ||
        order_len > REPLAY_THREADS) {
        return false;
    }
    for (size_t k = 0; k < order_len; k++) {
        queue[queued++] = order[k];
    }

    for (uint32_t i = 0; i < stats->switches; i++) {
        uint32_t tid = stats->trace[i];
        uint8_t cause = stats->causes[i];

        if (cause == SchedulerSwitchLockWait) {
            if (running == 0 || waiters == REPLAY_THREADS ||
                (!replay_take(waiting, &waiters, tid) && !replay_take(queue, &queued, tid))) {
                return false;
            }
            waiting[waiters++] = running;
            running = tid;
            continue;
        }

        if (cause == SchedulerSwitchYield || cause == SchedulerSwitchPreemption ||
            cause == SchedulerSwitchKernelPreemption) {
            if (running == 0 || queued == REPLAY_THREADS) {
                return false;
            }
            queue[queued++] = running;
        } else if (cause == SchedulerSwitchLeave && running != 0 && gone < REPLAY_THREADS) {
            left[gone++] = running;
        }

        if (queued != 0 && queue[0] == tid) {
            replay_take(queue, &queued, tid);
        } else if (!replay_take(waiting, &waiters, tid) && !replay_take(left, &gone, tid)) {
            return false;
        }
        running = tid;
    }

    return true;
}

/*
 * How many times the switches in the trace went from a thread of one process
 * to a thread of another, starting from the process the kernel had loaded:
 * the directory loads the scheduler should have made, and no more.
 */
static uint32_t trace_space_changes(const SchedulerStats *stats, const uint32_t *tids,
                                    const uint32_t *owners, size_t len, uint32_t first_owner)
{
    uint32_t changes = 0;
    uint32_t previous = first_owner;

    for (uint32_t i = 0; i < stats->switches && i < SCHEDULER_TRACE_LEN; i++) {
        for (size_t k = 0; k < len; k++) {
            if (tids[k] == stats->trace[i]) {
                changes += owners[k] != previous ? 1 : 0;
                previous = owners[k];
            }
        }
    }

    return changes;
}

/*
 * The switches a run made, and the check that each had one counted cause: a
 * switch nothing accounts for is one the scheduler made behind its own back.
 */
static void report_switches(const SchedulerStats *stats)
{
    serial_write("DEBUG: sched switches=");
    serial_write_dec(stats->switches);
    serial_write(" starts=");
    serial_write_dec(stats->starts);
    serial_write(" yields=");
    serial_write_dec(stats->yields);
    serial_write(" preemptions=");
    serial_write_dec(stats->preemptions);
    serial_write(" leaves=");
    serial_write_dec(stats->leaves);
    serial_write(" kernel_preemptions=");
    serial_write_dec(stats->kernel_preemptions);
    serial_write(" lock_waits=");
    serial_write_dec(stats->lock_waits);
    serial_write(" lock_handoffs=");
    serial_write_dec(stats->lock_handoffs);
    serial_write(" space_loads=");
    serial_write_dec(stats->space_loads);
    serial_write(" space_flushes=");
    serial_write_dec(stats->space_flushes);
    serial_write(" trace=");

    for (uint32_t i = 0; i < stats->switches && i < SCHEDULER_TRACE_LEN; i++) {
        if (i != 0) {
            serial_putc(',');
        }
        serial_write_dec(stats->trace[i]);
    }

    serial_putc('\n');

    qemu_test_check("sched_causes", stats->switches == stats->starts + stats->yields +
                                                           stats->preemptions +
                                                           stats->kernel_preemptions +
                                                           stats->lock_waits + stats->leaves);
}

typedef enum
{
    SchedBitBoth,
    SchedBitPrimary,
    SchedBitWorker
} sched_bit_owner_t;

typedef struct
{
    const char *name;
    uint32_t bit;
    sched_bit_owner_t owner;
} SchedCheck;

static const SchedCheck sched_checks[] = {
    {"sched_shared", APP_SCHED_SHARED, SchedBitBoth},
    {"sched_registers", APP_SCHED_REGISTERS, SchedBitBoth},
    {"sched_stack", APP_SCHED_STACK, SchedBitBoth},
    {"sched_block", APP_SCHED_BLOCK, SchedBitBoth},
    {"sched_last_error", APP_SCHED_LAST_ERROR, SchedBitBoth},
    {"sched_argument", APP_SCHED_ARGUMENT, SchedBitWorker},
    {"sched_own_blocks", APP_SCHED_OWN_BLOCKS, SchedBitPrimary},
    {"sched_sentinel", APP_SCHED_SENTINEL, SchedBitBoth},
};

#define SCHED_CHECKS_LEN (sizeof(sched_checks) / sizeof(sched_checks[0]))

/*
 * One check per bit, passed only when the thread that makes it made it: the
 * primary thread's through its process's exit code, the worker's through
 * what its start routine returned.
 */
static void report_bit_checks(const SchedCheck *checks, size_t checks_len, uint32_t primary_status,
                              const Thread *worker)
{
    uint32_t worker_status = worker->returned ? worker->exit_code : 0;

    serial_write("DEBUG: sched primary=");
    serial_write_hex8(primary_status);
    serial_write(" worker=");
    serial_write_hex8(worker_status);
    serial_putc('\n');

    bool primary_signed = APP_CHECKS_HAS_SIGNATURE(primary_status);
    bool worker_signed = APP_CHECKS_HAS_SIGNATURE(worker_status);

    for (size_t i = 0; i < checks_len; i++) {
        const SchedCheck *check = &checks[i];
        bool primary = primary_signed && (APP_CHECKS_BITS(primary_status) & check->bit) != 0;
        bool from_worker = worker_signed && (APP_CHECKS_BITS(worker_status) & check->bit) != 0;

        switch (check->owner) {
        case SchedBitPrimary:
            qemu_test_check(check->name, primary);
            break;
        case SchedBitWorker:
            qemu_test_check(check->name, from_worker);
            break;
        default:
            qemu_test_check(check->name, primary && from_worker);
            break;
        }
    }
}

/*
 * The two threads' own yields, and the timer, decide who runs: the controller
 * queues them and waits until neither can run any more. The primary thread
 * goes first, and each round both take a turn, then the primary yields once
 * more for the worker to return. Every switch but the controller's first and
 * the one out of the worker when it returns comes from ring 3, asked for or
 * forced by a tick.
 */
static void run_sched_threads_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    SyscallOrigins origins_before = syscall_origins();
    Thread *worker = NULL;

    scheduler_reset_stats();

    Win32Process *process = spawn_pair(context, BOOT_APPLICATION_MODULE_NAME, &worker);

    if (process == NULL) {
        qemu_test_check("sched_spawned", false);
        return;
    }

    Thread *primary = process_primary_thread(process);
    uint32_t tids[] = {primary->tid, worker->tid};
    uint32_t worker_tid = worker->tid;

    scheduler_run();

    const SchedulerStats *stats = scheduler_stats();
    SyscallOrigins origins = syscall_origins();

    report_switches(stats);

    qemu_test_check("sched_exited", process_outcome(process) == ProcessExited);
    qemu_test_check("sched_round_robin", stats->switches >= 2 * APP_SCHED_ROUNDS + 3 &&
                                             trace_is_round_robin(stats, tids, 2));
    qemu_test_check("sched_same_space", stats->space_loads == 0);
    qemu_test_check("sched_in_gate", stats->yields >= 2 * APP_SCHED_ROUNDS + 1 &&
                                         stats->starts == 1 && stats->leaves == 1);
    qemu_test_check("syscall_on_kernel_stack",
                    origins.from_user > origins_before.from_user &&
                        origins.off_kernel_stack == origins_before.off_kernel_stack);
    qemu_test_check("syscall_null_segments",
                    origins.with_program_segments == origins_before.with_program_segments);
    qemu_test_check("syscall_under_lock", origins.without_lock == origins_before.without_lock);
    qemu_test_check("sched_worker_exit", worker->returned && worker->state == ThreadTerminated &&
                                             APP_CHECKS_HAS_SIGNATURE(worker->exit_code));

    inspect(process);
    report_bit_checks(sched_checks, SCHED_CHECKS_LEN, process_exit_code(), worker);

    size_t left_mapped = process_reap(process);
    PhysSnapshot after = phys_snapshot(context->allocator);

    report_phys("after_reap", after);
    qemu_test_check("sched_threads_destroyed", thread_find(tids[0]) == NULL &&
                                                   thread_find(worker_tid) == NULL &&
                                                   no_program_current());
    qemu_test_check("sched_frames", left_mapped == 0 && programs_count() == 0 &&
                                        phys_snapshot_equal(after, baseline) &&
                                        cpu_read_cr3() == paging_kernel_space()->directory);
}

static const SchedCheck x87_checks[] = {
    {"x87_clean_start", APP_X87_CLEAN_START, SchedBitBoth},
    {"x87_control", APP_X87_CONTROL, SchedBitBoth},
    {"x87_stack", APP_X87_STACK, SchedBitBoth},
    {"x87_rounding", APP_X87_ROUNDING, SchedBitBoth},
    {"x87_argument", APP_X87_ARGUMENT, SchedBitWorker},
    {"x87_emptied", APP_X87_EMPTIED, SchedBitBoth},
};

#define X87_CHECKS_LEN (sizeof(x87_checks) / sizeof(x87_checks[0]))

/*
 * The x87 program's two threads, queued like the scheduler program's. Only
 * the threads can see their own x87 state, so the verdict is theirs; the
 * kernel checks that both finished and that nothing was left behind.
 */
static void run_x87_pair(const SuiteContext *context, bool preempted)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Thread *worker = NULL;

    scheduler_reset_stats();

    Win32Process *process = spawn_pair(context, first_program, &worker);

    if (process == NULL) {
        qemu_test_check("sched_spawned", false);
        return;
    }

    uint32_t tids[] = {process_primary_thread(process)->tid, worker->tid};

    scheduler_run();

    const SchedulerStats *stats = scheduler_stats();

    report_switches(stats);

    qemu_test_check("sched_exited", process_outcome(process) == ProcessExited);
    qemu_test_check("sched_switched", stats->switches > 2);
    qemu_test_check("sched_worker_exit", worker->returned && worker->state == ThreadTerminated &&
                                             APP_CHECKS_HAS_SIGNATURE(worker->exit_code));

    if (preempted) {
        qemu_test_check("sched_no_yields", stats->yields == 0 && stats->preemptions > 0);
    }

    inspect(process);
    report_bit_checks(x87_checks, X87_CHECKS_LEN, process_exit_code(), worker);

    size_t left_mapped = process_reap(process);
    PhysSnapshot after = phys_snapshot(context->allocator);

    report_phys("after_reap", after);
    qemu_test_check("sched_threads_destroyed", thread_find(tids[0]) == NULL &&
                                                   thread_find(tids[1]) == NULL &&
                                                   no_program_current());
    qemu_test_check("sched_frames", left_mapped == 0 && programs_count() == 0 &&
                                        phys_snapshot_equal(after, baseline) &&
                                        cpu_read_cr3() == paging_kernel_space()->directory);
}

/*
 * Twice, because a thread switched away from is saved with FNSAVE, which
 * also reinitializes the unit: a new thread's own initialization shows only
 * when the thread before it ended with its state still in the unit, as the
 * first run's primary thread does when it exits.
 */
static void run_sched_x87_checks(const SuiteContext *context, bool preempted)
{
    for (uint32_t run = 1; run <= SCHED_X87_RUNS; run++) {
        serial_write("DEBUG: x87 run=");
        serial_write_dec(run);
        serial_putc('\n');

        run_x87_pair(context, preempted);
    }
}

/*
 * One program, nothing else queued: every tick lands while it runs, in its
 * own code or in the kernel's, and none can switch it away, since nothing
 * else waits for the CPU or the kernel lock (ADR-352).
 */
static void run_timer_tick_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);

    scheduler_reset_stats();

    Win32Process *process = spawn_named(context, BOOT_APPLICATION_MODULE_NAME);

    if (process == NULL) {
        qemu_test_check("timer_spawned", false);
        return;
    }

    process_queue(process);
    scheduler_run();

    const SchedulerStats *stats = scheduler_stats();

    serial_write("DEBUG: timer ticks=");
    serial_write_dec(stats->ticks);
    serial_write(" kernel_ticks=");
    serial_write_dec(stats->kernel_ticks);
    serial_putc('\n');

    inspect(process);
    uint32_t status = process_exit_code();
    bool signed_status =
        process_outcome(process) == ProcessExited && APP_CHECKS_HAS_SIGNATURE(status);

    qemu_test_check("timer_program_advanced",
                    signed_status && (APP_CHECKS_BITS(status) & APP_TICKS_ADVANCED) != 0);
    qemu_test_check("timer_program_monotonic",
                    signed_status && (APP_CHECKS_BITS(status) & APP_TICKS_MONOTONIC) != 0);
    qemu_test_check("timer_ticks", stats->ticks >= APP_TICKS_WANTED);
    qemu_test_check("timer_kernel_ticks", stats->kernel_preemptions == 0 && stats->lock_waits == 0);

    size_t left_mapped = process_reap(process);

    qemu_test_check("timer_frames",
                    left_mapped == 0 && programs_count() == 0 &&
                        phys_snapshot_equal(phys_snapshot(context->allocator), baseline));
}

/*
 * The RTC is a clock the PIT does not drive, so it can tell whether ticks
 * went missing. Only its seconds register is read.
 */
#define KERNEL_WORK_SIZE 0x10000U
#define KERNEL_WORK_TICKS_WANTED 50U
#define KERNEL_WORK_TICKS_LIMIT 150U
/* Far more rounds of work than one second of a slow 486 can run. */
#define KERNEL_WORK_ROUNDS_LIMIT 2000000U
/* Milliseconds by the timer, well inside one second of the chip's. */
#define KERNEL_WORK_INTO_SECOND 300U

static uint8_t kernel_work_buffer[KERNEL_WORK_SIZE];

static uint8_t rtc_seconds(void)
{
    return rtc_seconds_raw();
}

/*
 * Long kernel work from one RTC second to the next, the scheduler's tick
 * count read either side of it. Returns false if the second never ended.
 */
static bool work_one_second(uint32_t *ticks_out)
{
    uint8_t start = rtc_seconds();
    uint32_t rounds = 0;

    /* Start on an edge, so the span measured is one whole second. */
    while (rtc_seconds() == start) {
        memset(kernel_work_buffer, (int) rounds, sizeof(kernel_work_buffer));
        if (++rounds == KERNEL_WORK_ROUNDS_LIMIT) {
            return false;
        }
    }

    uint8_t second = rtc_seconds();
    uint32_t before = scheduler_ticks();

    while (rtc_seconds() == second) {
        memset(kernel_work_buffer, (int) rounds, sizeof(kernel_work_buffer));
        if (++rounds == 2U * KERNEL_WORK_ROUNDS_LIMIT) {
            return false;
        }
    }

    *ticks_out = scheduler_ticks() - before;
    return true;
}

/* The chip's next second by its own register, then @p milliseconds of the timer's. */
static void wait_into_second(uint32_t milliseconds)
{
    uint8_t second = rtc_seconds();

    while (rtc_seconds() == second) {
    }

    uint32_t start = scheduler_milliseconds();

    while (scheduler_milliseconds() - start < milliseconds) {
    }
}

/*
 * A timer that lost a second does not tell how far into the chip's second a
 * moment is. A read in mid-second finds that out, and the chip's next second
 * puts it right, with no read at its start to see it begin (ADR-356).
 */
static bool milliseconds_found_again(void)
{
    RtcTime now;

    wait_into_second(2U * KERNEL_WORK_INTO_SECOND);
    if (!rtc_read(&now)) {
        return false;
    }
    wait_into_second(KERNEL_WORK_INTO_SECOND);

    /* The time told is the last tick's, less than 65 ms back. */
    return rtc_read(&now) && now.millisecond + 65U > KERNEL_WORK_INTO_SECOND &&
           now.millisecond <= KERNEL_WORK_INTO_SECOND + 20U;
}

/*
 * The lost ticks of the protected runtime, and their fix (ADR-079). A second
 * of kernel work in an interruptible section sees about a hundred ticks, and
 * none of them counts as the kernel being preempted. The same work with
 * interrupts off sees no tick at all: the controller latches one and delivers
 * it afterwards.
 */
static void run_timer_kernel_work_checks(void)
{
    uint32_t closed_ticks = 0;
    uint32_t open_ticks = 0;

    scheduler_reset_stats();

    irq_window_enter();
    bool open_measured = work_one_second(&open_ticks);
    irq_window_leave();

    bool closed_measured = work_one_second(&closed_ticks);

    irq_window_enter();
    bool found_again = milliseconds_found_again();
    irq_window_leave();

    const SchedulerStats *stats = scheduler_stats();

    serial_write("DEBUG: kernel_work closed_ticks=");
    serial_write_dec(closed_ticks);
    serial_write(" open_ticks=");
    serial_write_dec(open_ticks);
    serial_write(" window_ticks=");
    serial_write_dec(stats->window_ticks);
    serial_write(" kernel_ticks=");
    serial_write_dec(stats->kernel_ticks);
    serial_putc('\n');

    qemu_test_check("kernel_work_rtc", closed_measured && open_measured);
    qemu_test_check("kernel_work_ticks_lost_when_closed", closed_ticks <= 1);
    qemu_test_check("kernel_work_ticks_kept_when_open", open_ticks >= KERNEL_WORK_TICKS_WANTED &&
                                                            open_ticks <= KERNEL_WORK_TICKS_LIMIT);
    qemu_test_check("kernel_work_window_ticks", stats->window_ticks >= open_ticks);
    qemu_test_check("kernel_work_kernel_ticks", stats->kernel_ticks == 0);
    qemu_test_check("kernel_work_milliseconds", found_again);
    qemu_test_check("kernel_work_closed_again",
                    !irq_window_is_open() && (cpu_read_eflags() & 0x200U) == 0);
}

/* irq.stress's factor: twenty interrupts a tick, half a millisecond a quantum. */
#define IRQ_STRESS_FACTOR 20U

/*
 * A stress run speeds the timer up, not time (ADR-354): a second of work in
 * an interruptible section still counts about a hundred ticks while the
 * interrupts come twenty times as often, and two threads spinning in ring 3
 * are preempted at every interrupt rather than at every tick.
 */
static void run_irq_stress_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    uint32_t open_ticks = 0;
    Thread *worker = NULL;

    scheduler_set_stress(IRQ_STRESS_FACTOR);
    scheduler_reset_stats();

    irq_window_enter();
    bool measured = work_one_second(&open_ticks);
    irq_window_leave();

    uint32_t interrupts = scheduler_stats()->window_ticks;

    scheduler_reset_stats();

    uint32_t before = scheduler_ticks();
    Win32Process *process = spawn_pair(context, BOOT_APPLICATION_MODULE_NAME, &worker);

    if (process != NULL) {
        scheduler_run();
    }

    uint32_t elapsed = scheduler_ticks() - before;
    uint32_t preemptions = scheduler_stats()->preemptions;

    scheduler_set_stress(1);

    serial_write("DEBUG: stress open_ticks=");
    serial_write_dec(open_ticks);
    serial_write(" interrupts=");
    serial_write_dec(interrupts);
    serial_write(" elapsed=");
    serial_write_dec(elapsed);
    serial_write(" preemptions=");
    serial_write_dec(preemptions);
    serial_putc('\n');

    qemu_test_check("stress_time_kept", measured && open_ticks >= KERNEL_WORK_TICKS_WANTED &&
                                            open_ticks <= KERNEL_WORK_TICKS_LIMIT);
    qemu_test_check("stress_interrupts_faster",
                    interrupts >= open_ticks * (IRQ_STRESS_FACTOR / 2U));
    /*
     * Preempted only at ticks, the pair would be switched at most once a tick
     * that elapsed, counting the two the primary spins alone at its end: more
     * preemptions than ticks means quanta ended between ticks.
     */
    qemu_test_check("stress_quanta_shorter", process != NULL &&
                                                 process_outcome(process) == ProcessExited &&
                                                 preemptions > elapsed && scheduler_stress() == 1);

    size_t left_mapped = process != NULL ? process_reap(process) : 0;

    qemu_test_check("stress_frames",
                    left_mapped == 0 && programs_count() == 0 &&
                        phys_snapshot_equal(phys_snapshot(context->allocator), baseline));
}

/* sched.park_storm's factor, the most a run may have: a hundred microseconds a quantum. */
#define PARK_STORM_FACTOR PIT_STRESS_MAX
/* Some fourteen thousand under that stress; under two hundred without it. */
#define PARK_STORM_KERNEL_TICKS 2000U

/*
 * A thread parks and is switched away in one step (ADR-353). Parked half a
 * million times under a hundred interrupts a tick, a thread whose state said
 * parked a few instructions before its switch would sooner or later be
 * interrupted in between, and switching it away as a running thread panics.
 * The ticks it took in the kernel show the interrupts came while it ran
 * there.
 */
static void run_sched_park_storm_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    process_outcome_t outcome = ProcessFailed;
    uint32_t parks = 0;

    syscall_allow_yield(true);
    scheduler_set_stress(PARK_STORM_FACTOR);
    scheduler_reset_stats();

    Win32Process *process = spawn_named(context, BOOT_APPLICATION_MODULE_NAME);

    if (process != NULL) {
        outcome = process_start(process);
        while (outcome == ProcessParked && parks <= APP_PARK_STORM_TURNS) {
            parks++;
            outcome = process_resume(process);
        }
    }

    uint32_t kernel_ticks = scheduler_stats()->kernel_ticks;

    scheduler_set_stress(1);
    syscall_allow_yield(false);

    serial_write("DEBUG: park_storm parks=");
    serial_write_dec(parks);
    serial_write(" kernel_ticks=");
    serial_write_dec(kernel_ticks);
    serial_putc('\n');

    qemu_test_check("park_storm_parks", parks == APP_PARK_STORM_TURNS);
    qemu_test_check("park_storm_exited", process != NULL && outcome == ProcessExited &&
                                             process_exit_code_of(process) == APP_PARK_STORM_DONE);
    qemu_test_check("park_storm_interrupted", kernel_ticks >= PARK_STORM_KERNEL_TICKS);

    size_t left_mapped = process != NULL ? process_reap(process) : 0;

    qemu_test_check("park_storm_frames",
                    left_mapped == 0 && programs_count() == 0 &&
                        phys_snapshot_equal(phys_snapshot(context->allocator), baseline));
}

/* The first word of a process's sentinel page, read through its tables without loading them. */
static bool sched_word(const Win32Process *process, uint32_t *word_out)
{
    const VmSpace *space = process_space_of(process);

    return space != NULL && user_copy_from(space, word_out, APP_SCHED_ADDRESS, sizeof(*word_out));
}

/*
 * A's two threads and then B's are queued, and their yields and the timer
 * decide who runs. Switches inside a process leave CR3 alone and switches
 * between them load the other directory, one for every change of process in
 * the order the threads ran, counting the controller's first switch, which
 * leaves B's space, the last one spawned, for A's.
 */
static void run_sched_processes_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Thread *workers[2] = {NULL, NULL};
    Win32Process *processes[2];

    scheduler_reset_stats();

    processes[0] = spawn_pair(context, BOOT_APPLICATION_MODULE_NAME, &workers[0]);
    processes[1] =
        processes[0] != NULL ? spawn_pair(context, NEXT_PROGRAM_NAME, &workers[1]) : NULL;

    if (processes[1] == NULL) {
        qemu_test_check("sched_spawned", false);
        return;
    }

    uint32_t tids[] = {process_primary_thread(processes[0])->tid, workers[0]->tid,
                       process_primary_thread(processes[1])->tid, workers[1]->tid};
    uint32_t owners[] = {0, 0, 1, 1};

    scheduler_run();

    const SchedulerStats *stats = scheduler_stats();

    report_switches(stats);

    uint32_t words[2] = {0, 0};
    bool same_va = sched_word(processes[0], &words[0]) && sched_word(processes[1], &words[1]) &&
                   words[0] == SENTINEL_FIRST && words[1] == SENTINEL_SECOND;

    qemu_test_check("sched_exited", process_outcome(processes[0]) == ProcessExited &&
                                        process_outcome(processes[1]) == ProcessExited);
    qemu_test_check("sched_round_robin", stats->switches >= SCHED_PROCESSES_SWITCHES &&
                                             trace_is_round_robin(stats, tids, 4));
    qemu_test_check("sched_cr3_switches",
                    stats->space_loads == trace_space_changes(stats, tids, owners, 4, 1));
    qemu_test_check("sched_same_va", same_va);

    for (size_t i = 0; i < 2; i++) {
        inspect(processes[i]);
        report_bit_checks(sched_checks, SCHED_CHECKS_LEN, process_exit_code(), workers[i]);
    }

    size_t left_mapped = process_reap(processes[0]) + process_reap(processes[1]);
    PhysSnapshot after = phys_snapshot(context->allocator);

    report_phys("after_reap", after);
    qemu_test_check("sched_frames", left_mapped == 0 && programs_count() == 0 &&
                                        phys_snapshot_equal(after, baseline) &&
                                        cpu_read_cr3() == paging_kernel_space()->directory);
}

static const SchedCheck spin_checks[] = {
    {"spin_progress", APP_SPIN_PROGRESS, SchedBitBoth},
    {"spin_registers", APP_SPIN_REGISTERS, SchedBitBoth},
    {"spin_block", APP_SPIN_BLOCK, SchedBitBoth},
    {"spin_sentinel", APP_SPIN_SENTINEL, SchedBitBoth},
    {"spin_argument", APP_SPIN_ARGUMENT, SchedBitWorker},
};

#define SPIN_CHECKS_LEN (sizeof(spin_checks) / sizeof(spin_checks[0]))

/*
 * Threads that never call the kernel, so only the timer can move the CPU
 * from one to the next: no yield is ever made, and every switch is a
 * preemption except the controller's first and the one out of each thread
 * that ends with another still queued. Nothing ever finds the kernel running.
 */
static void run_sched_preempt_checks(const SuiteContext *context, size_t processes_len)
{
    const char *const names[] = {first_program, second_program};
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    SyscallOrigins origins_before = syscall_origins();
    Win32Process *processes[2] = {NULL, NULL};
    Thread *workers[2] = {NULL, NULL};
    uint32_t tids[4];
    uint32_t owners[4];

    scheduler_reset_stats();

    for (size_t i = 0; i < processes_len; i++) {
        processes[i] = spawn_pair(context, names[i], &workers[i]);

        if (processes[i] == NULL) {
            qemu_test_check("sched_spawned", false);
            return;
        }

        tids[2 * i] = process_primary_thread(processes[i])->tid;
        tids[2 * i + 1] = workers[i]->tid;
        owners[2 * i] = (uint32_t) i;
        owners[2 * i + 1] = (uint32_t) i;
    }

    size_t threads_len = 2 * processes_len;

    scheduler_run();

    const SchedulerStats *stats = scheduler_stats();
    SyscallOrigins origins = syscall_origins();
    bool exited = true;

    report_switches(stats);

    for (size_t i = 0; i < processes_len; i++) {
        exited = exited && process_outcome(processes[i]) == ProcessExited;
    }

    qemu_test_check("sched_exited", exited);
    qemu_test_check("sched_no_yields", stats->yields == 0);
    qemu_test_check("sched_preempted", stats->preemptions >= APP_SPIN_TURNS && stats->starts == 1 &&
                                           stats->leaves == threads_len - 1);
    qemu_test_check("sched_round_robin", trace_is_round_robin(stats, tids, threads_len));
    qemu_test_check("timer_kernel_ticks", stats->ticks > 0 && kernel_ticks_accounted(stats));
    qemu_test_check("syscall_on_kernel_stack",
                    origins.from_user > origins_before.from_user &&
                        origins.off_kernel_stack == origins_before.off_kernel_stack);
    qemu_test_check("syscall_null_segments",
                    origins.with_program_segments == origins_before.with_program_segments);
    qemu_test_check("syscall_under_lock", origins.without_lock == origins_before.without_lock);

    if (processes_len == 2) {
        uint32_t words[2] = {0, 0};

        qemu_test_check("sched_cr3_switches",
                        stats->space_loads ==
                            trace_space_changes(stats, tids, owners, threads_len, 1));
        qemu_test_check("sched_same_va", sched_word(processes[0], &words[0]) &&
                                             sched_word(processes[1], &words[1]) &&
                                             words[0] == SENTINEL_FIRST &&
                                             words[1] == SENTINEL_SECOND);
    } else {
        qemu_test_check("sched_same_space", stats->space_loads == 0);
    }

    size_t left_mapped = 0;

    for (size_t i = 0; i < processes_len; i++) {
        inspect(processes[i]);
        report_bit_checks(spin_checks, SPIN_CHECKS_LEN, process_exit_code(), workers[i]);
    }

    for (size_t i = 0; i < processes_len; i++) {
        left_mapped += process_reap(processes[i]);
    }

    PhysSnapshot after = phys_snapshot(context->allocator);

    report_phys("after_reap", after);
    qemu_test_check("sched_frames", left_mapped == 0 && programs_count() == 0 &&
                                        phys_snapshot_equal(after, baseline) &&
                                        cpu_read_cr3() == paging_kernel_space()->directory);
}

static const SchedCheck wait_checks[] = {
    {"wait_refused", APP_WAIT_REFUSED, SchedBitBoth},
    {"wait_result", APP_WAIT_RESULT, SchedBitPrimary},
    {"wait_ended", APP_WAIT_ENDED, SchedBitPrimary},
    {"wait_held", APP_WAIT_HELD, SchedBitWorker},
};

#define WAIT_CHECKS_LEN (sizeof(wait_checks) / sizeof(wait_checks[0]))

/*
 * The waiting program's two threads, the worker told its own TID, which only
 * the controller knows before it runs. The primary blocks in its wait once
 * and is woken only by the worker's return; with EXIT_WHILE_BLOCKED the
 * worker ends the process instead, and the primary never runs again.
 */
static void run_sched_wait_checks(const SuiteContext *context, bool worker_exits)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Thread *worker = NULL;
    uint32_t start;

    scheduler_reset_stats();

    Win32Process *process = spawn_pair(context, BOOT_APPLICATION_MODULE_NAME, &worker);

    if (process == NULL || !find_worker(process, &start)) {
        qemu_test_check("sched_spawned", false);
        return;
    }

    thread_set_start(worker, start, worker->tid);

    Thread *primary = process_primary_thread(process);
    uint32_t tids[] = {primary->tid, worker->tid};

    scheduler_run();

    const SchedulerStats *stats = scheduler_stats();
    uint32_t last = stats->switches != 0 && stats->switches <= SCHEDULER_TRACE_LEN
                        ? stats->trace[stats->switches - 1]
                        : 0;

    report_switches(stats);
    serial_write("DEBUG: sched blocks=");
    serial_write_dec(stats->blocks);
    serial_write(" wakes=");
    serial_write_dec(stats->wakes);
    serial_putc('\n');

    inspect(process);
    qemu_test_check("sched_exited", process_outcome(process) == ProcessExited);
    qemu_test_check("sched_round_robin", trace_is_round_robin(stats, tids, 2));

    if (worker_exits) {
        uint32_t status = process_exit_code();
        uint32_t wanted = APP_WAIT_REFUSED | APP_WAIT_HELD;

        serial_write("DEBUG: sched worker=");
        serial_write_hex8(status);
        serial_putc('\n');

        qemu_test_check("sched_worker_bits", APP_CHECKS_HAS_SIGNATURE(status) &&
                                                 (APP_CHECKS_BITS(status) & wanted) == wanted);
        qemu_test_check("sched_blocked_stopped", stats->blocks == 1 && stats->wakes == 0 &&
                                                     primary->state == ThreadTerminated &&
                                                     last == tids[1]);
    } else {
        /* The worker's return is what put the primary back: it ran last, right after. */
        qemu_test_check("sched_blocked_woken",
                        stats->blocks == 1 && stats->wakes == 1 && last == tids[0] &&
                            stats->trace[stats->switches - 2] == tids[1] && worker->returned);
        report_bit_checks(wait_checks, WAIT_CHECKS_LEN, process_exit_code(), worker);
    }

    size_t left_mapped = process_reap(process);
    PhysSnapshot after = phys_snapshot(context->allocator);

    report_phys("after_reap", after);
    qemu_test_check("sched_threads_destroyed", thread_find(tids[0]) == NULL &&
                                                   thread_find(tids[1]) == NULL &&
                                                   no_program_current());
    qemu_test_check("sched_frames", left_mapped == 0 && programs_count() == 0 &&
                                        phys_snapshot_equal(after, baseline) &&
                                        cpu_read_cr3() == paging_kernel_space()->directory);
}

/*
 * The process ends after one turn each: the primary thread calls ExitProcess
 * with the worker queued for its next turn, or the worker faults with the
 * primary queued. Either way the thread left waiting never runs again, and
 * the process is reaped with it.
 */
static void run_sched_early_end_checks(const SuiteContext *context, bool worker_faults)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Thread *worker = NULL;

    scheduler_reset_stats();

    Win32Process *process = spawn_pair(context, BOOT_APPLICATION_MODULE_NAME, &worker);

    if (process == NULL) {
        qemu_test_check("sched_spawned", false);
        return;
    }

    Thread *primary = process_primary_thread(process);
    uint32_t tids[] = {primary->tid, worker->tid};

    scheduler_run();

    const SchedulerStats *stats = scheduler_stats();

    report_switches(stats);
    inspect(process);

    /*
     * However the two took their turns, the thread that ended the process
     * made the last switch-in there was: nothing ran after it.
     */
    bool last_ran = stats->switches != 0 && stats->switches <= SCHEDULER_TRACE_LEN &&
                    stats->trace[stats->switches - 1] == tids[worker_faults ? 1 : 0] &&
                    trace_is_round_robin(stats, tids, 2);

    if (worker_faults) {
        qemu_test_check("sched_faulted", process_outcome(process) == ProcessFaulted &&
                                             process_exception_code() == SCHED_ACCESS_VIOLATION &&
                                             process_exit_code() == PROCESS_ABNORMAL_EXIT_CODE);
        qemu_test_check("sched_sibling_stopped", primary->state == ThreadTerminated && last_ran);
    } else {
        uint32_t wanted = APP_SCHED_SHARED | APP_SCHED_REGISTERS | APP_SCHED_STACK |
                          APP_SCHED_BLOCK | APP_SCHED_LAST_ERROR | APP_SCHED_SENTINEL |
                          APP_SCHED_OWN_BLOCKS;
        uint32_t status = process_exit_code();

        serial_write("DEBUG: sched primary=");
        serial_write_hex8(status);
        serial_putc('\n');

        qemu_test_check("sched_exited", process_outcome(process) == ProcessExited);
        qemu_test_check("sched_primary_bits", APP_CHECKS_HAS_SIGNATURE(status) &&
                                                  (APP_CHECKS_BITS(status) & wanted) == wanted);
        qemu_test_check("sched_sibling_stopped",
                        worker->state == ThreadTerminated && !worker->returned && last_ran);
    }

    size_t left_mapped = process_reap(process);
    PhysSnapshot after = phys_snapshot(context->allocator);

    report_phys("after_reap", after);
    qemu_test_check("sched_threads_destroyed",
                    thread_find(tids[0]) == NULL && thread_find(tids[1]) == NULL);
    qemu_test_check("sched_frames", left_mapped == 0 && programs_count() == 0 &&
                                        phys_snapshot_equal(after, baseline) &&
                                        cpu_read_cr3() == paging_kernel_space()->directory);
}

/*
 * A's two threads are queued, then a program that faults at once. It runs
 * when A's worker yields, and when it dies the CPU goes on to A, which
 * finishes every turn as if nothing had happened.
 */
static void run_sched_fault_other_runs_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Thread *worker = NULL;

    scheduler_reset_stats();

    Win32Process *survivor = spawn_pair(context, BOOT_APPLICATION_MODULE_NAME, &worker);
    Win32Process *faulting = survivor != NULL ? spawn_named(context, NEXT_PROGRAM_NAME) : NULL;

    if (faulting == NULL) {
        qemu_test_check("sched_spawned", false);
        return;
    }

    process_queue(faulting);

    uint32_t tids[] = {process_primary_thread(survivor)->tid, worker->tid,
                       process_primary_thread(faulting)->tid};
    uint32_t owners[] = {0, 0, 1};

    scheduler_run();

    const SchedulerStats *stats = scheduler_stats();

    report_switches(stats);

    inspect(faulting);
    qemu_test_check("sched_fault_contained",
                    process_outcome(faulting) == ProcessFaulted &&
                        process_exception_code() == SCHED_ACCESS_VIOLATION &&
                        process_exit_code() == PROCESS_ABNORMAL_EXIT_CODE);
    qemu_test_check("sched_exited", process_outcome(survivor) == ProcessExited);
    qemu_test_check("sched_round_robin",
                    trace_is_round_robin(stats, tids, 3) &&
                        stats->space_loads == trace_space_changes(stats, tids, owners, 3, 1));

    inspect(survivor);
    report_bit_checks(sched_checks, SCHED_CHECKS_LEN, process_exit_code(), worker);

    size_t left_mapped = process_reap(faulting) + process_reap(survivor);
    PhysSnapshot after = phys_snapshot(context->allocator);

    report_phys("after_reap", after);
    qemu_test_check("sched_frames", left_mapped == 0 && programs_count() == 0 &&
                                        phys_snapshot_equal(after, baseline) &&
                                        cpu_read_cr3() == paging_kernel_space()->directory);
}

typedef struct
{
    const char *name;
    uint32_t bit;
} StatusCheck;

static const StatusCheck thread_checks[] = {
    {"threads_created", APP_THREADS_CREATED},
    {"threads_argument", APP_THREADS_ARGUMENT},
    {"threads_stacks", APP_THREADS_STACKS},
    {"threads_still_active", APP_THREADS_STILL_ACTIVE},
    {"threads_exit_code", APP_THREADS_EXIT_CODE},
    {"threads_exit_thread", APP_THREADS_EXIT_THREAD},
    {"threads_bad_handle", APP_THREADS_BAD_HANDLE},
    {"threads_flags", APP_THREADS_FLAGS},
    {"threads_cycles", APP_THREADS_CYCLES_DONE},
};

#define THREAD_CHECKS_LEN (sizeof(thread_checks) / sizeof(thread_checks[0]))

/* One check per bit of a status its program exited with, all made by the program. */
static void report_status_checks(const StatusCheck *checks, size_t checks_len, uint32_t status)
{
    serial_write("DEBUG: status=");
    serial_write_hex8(status);
    serial_putc('\n');

    for (size_t i = 0; i < checks_len; i++) {
        qemu_test_check(checks[i].name, APP_CHECKS_HAS_SIGNATURE(status) &&
                                            (APP_CHECKS_BITS(status) & checks[i].bit) != 0);
    }
}

static const StatusCheck timeout_checks[] = {
    {"timeout_polled", APP_TIMEOUT_POLLED},
    {"timeout_expired", APP_TIMEOUT_EXPIRED},
    {"timeout_waited", APP_TIMEOUT_WAITED},
    {"timeout_still_active", APP_TIMEOUT_STILL_ACTIVE},
    {"timeout_signalled", APP_TIMEOUT_SIGNALLED},
    {"sleep_slept", APP_TIMEOUT_SLEPT},
    {"sleep_tick_count", APP_TIMEOUT_TICK_COUNT},
    {"sleep_zero", APP_TIMEOUT_SLEEP_ZERO},
    {"sleep_order", APP_TIMEOUT_SLEEP_ORDER},
};

#define TIMEOUT_CHECKS_LEN (sizeof(timeout_checks) / sizeof(timeout_checks[0]))

static const StatusCheck timeout_busy_checks[] = {
    {"timeout_busy_call_long", APP_TIMEOUT_BUSY_CALL_LONG},
    {"timeout_served_before_return", APP_TIMEOUT_BUSY_BEFORE_RETURN},
    {"timeout_busy_not_early", APP_TIMEOUT_BUSY_NOT_EARLY},
    {"timeout_busy_in_call", APP_TIMEOUT_BUSY_IN_CALL},
    {"timeout_under_spinners", APP_TIMEOUT_BUSY_SPINNERS},
};

#define TIMEOUT_BUSY_CHECKS_LEN (sizeof(timeout_busy_checks) / sizeof(timeout_busy_checks[0]))

static const StatusCheck kernel_switch_checks[] = {
    {"kswitch_x87", APP_KSWITCH_X87},
    {"kswitch_sibling_ran", APP_KSWITCH_SIBLING_RAN},
    {"kswitch_space_kept", APP_KSWITCH_SPACE},
    {"kswitch_uncut", APP_KSWITCH_UNCUT},
};

#define KERNEL_SWITCH_CHECKS_LEN (sizeof(kernel_switch_checks) / sizeof(kernel_switch_checks[0]))

static const StatusCheck kernel_lock_checks[] = {
    {"klock_exclusive", APP_KLOCK_EXCLUSIVE},
    {"klock_fifo", APP_KLOCK_FIFO},
    {"klock_handoff_first", APP_KLOCK_HANDOFF_FIRST},
    {"klock_fault_address", APP_KLOCK_FAULT_ADDRESS},
};

#define KERNEL_LOCK_CHECKS_LEN (sizeof(kernel_lock_checks) / sizeof(kernel_lock_checks[0]))

/* sched.kernel_lock's switches inside the kernel: three for the probers, two for the faulters. */
#define KERNEL_LOCK_TURNS 5U

static const StatusCheck kernel_time_checks[] = {
    {"ktime_calls_long", APP_KTIME_CALLS_LONG},
    {"ktime_ticks_kept", APP_KTIME_TICKS_KEPT},
    {"ktime_interleaved", APP_KTIME_INTERLEAVED},
};

#define KERNEL_TIME_CHECKS_LEN (sizeof(kernel_time_checks) / sizeof(kernel_time_checks[0]))

static const StatusCheck kernel_preempt_checks[] = {
    {"kpreempt_call_long", APP_KPREEMPT_CALL_LONG},
    {"kpreempt_turns", APP_KPREEMPT_TURNS_TAKEN},
};

#define KERNEL_PREEMPT_CHECKS_LEN (sizeof(kernel_preempt_checks) / sizeof(kernel_preempt_checks[0]))

static const StatusCheck interlocked_checks[] = {
    {"interlocked_increments", APP_INTERLOCKED_INCREMENTS},
    {"interlocked_tokens", APP_INTERLOCKED_TOKENS},
};

#define INTERLOCKED_CHECKS_LEN (sizeof(interlocked_checks) / sizeof(interlocked_checks[0]))

/* How often a tick has to have stopped a thread for the run to mean anything. */
#define INTERLOCKED_SWITCHES 50U

/* thread.interlocked's quanta: a fifty-third of a tick, a fifth of a millisecond. */
#define INTERLOCKED_STRESS 53U

static const StatusCheck torture_checks[] = {
    {"torture_memory", APP_TORTURE_MEMORY},
    {"torture_copies", APP_TORTURE_COPIES},
    {"torture_interlocked", APP_TORTURE_INTERLOCKED},
    {"torture_events", APP_TORTURE_EVENTS},
    {"torture_sections", APP_TORTURE_SECTIONS},
    {"torture_children", APP_TORTURE_CHILDREN},
    {"torture_kills", APP_TORTURE_KILLS},
    {"torture_running", APP_TORTURE_RUNNING},
};

#define TORTURE_CHECKS_LEN (sizeof(torture_checks) / sizeof(torture_checks[0]))

/* The least the torture's run is to show of switches inside the kernel and waits for its lock. */
#define TORTURE_KERNEL_PREEMPTIONS 50U
#define TORTURE_LOCK_WAITS 5U

static const StatusCheck tls_checks[] = {
    {"tls_allocated", APP_TLS_ALLOCATED},   {"tls_new_thread_zero", APP_TLS_NEW_THREAD_ZERO},
    {"tls_per_thread", APP_TLS_PER_THREAD}, {"tls_realloc_zero", APP_TLS_REALLOC_ZERO},
    {"tls_bad_index", APP_TLS_BAD_INDEX},   {"tls_last_error", APP_TLS_LAST_ERROR},
    {"tls_exhausted", APP_TLS_EXHAUSTED},   {"tls_any_slot", APP_TLS_ANY_SLOT},
};

#define TLS_CHECKS_LEN (sizeof(tls_checks) / sizeof(tls_checks[0]))

static const StatusCheck critsec_checks[] = {
    {"critsec_initialized", APP_CRITSEC_INITIALIZED},
    {"critsec_exclusive", APP_CRITSEC_EXCLUSIVE},
    {"critsec_recursion", APP_CRITSEC_RECURSION},
    {"critsec_fields", APP_CRITSEC_FIELDS},
    {"critsec_not_owner", APP_CRITSEC_NOT_OWNER},
    {"critsec_freed", APP_CRITSEC_FREED},
    {"critsec_deleted", APP_CRITSEC_DELETED},
    {"critsec_reinitialized", APP_CRITSEC_REINITIALIZED},
    {"critsec_many", APP_CRITSEC_MANY},
};

#define CRITSEC_CHECKS_LEN (sizeof(critsec_checks) / sizeof(critsec_checks[0]))

static const StatusCheck critsec_fought_checks[] = {
    {"critsec_fought_alone", APP_CRITSEC_FOUGHT_ALONE},
    {"critsec_fought_counted", APP_CRITSEC_FOUGHT_COUNTED},
};

#define CRITSEC_FOUGHT_CHECKS_LEN (sizeof(critsec_fought_checks) / sizeof(critsec_fought_checks[0]))

/* The least that shows a fight: how often a thread had to wait for another's leave. */
#define CRITSEC_FOUGHT_WAITS 200U

/* One check to a line, in the order the program makes them; clang-format would pack them. */
/* clang-format off */
static const StatusCheck copy_lifetime_checks[] = {
    {"copy_survives_callback", APP_COPY_CALLBACK},
    {"worker_scribbled", APP_COPY_SCRIBBLED},
    {"copy_survives_block", APP_COPY_BLOCK},
    {"copy_out_revalidated", APP_COPY_REVALIDATED},
    {"copy_in_refused", APP_COPY_REFUSED},
};
/* clang-format on */

#define COPY_LIFETIME_CHECKS_LEN (sizeof(copy_lifetime_checks) / sizeof(copy_lifetime_checks[0]))

static const StatusCheck handle_stale_checks[] = {
    {"handle_slot_reused", APP_HANDLE_REUSED},
    {"handle_value_distinct", APP_HANDLE_DISTINCT},
    {"handle_stale_refused", APP_HANDLE_STALE_REFUSED},
    {"handle_new_works", APP_HANDLE_NEW_WORKS},
    {"handle_type_checked", APP_HANDLE_TYPE_CHECKED},
};

#define HANDLE_STALE_CHECKS_LEN (sizeof(handle_stale_checks) / sizeof(handle_stale_checks[0]))

/* Every thread and frame a finished process had, given back by its reap. */
static void check_reaped(const SuiteContext *context, Win32Process *const *processes,
                         size_t processes_len, PhysSnapshot baseline)
{
    size_t left_mapped = 0;

    for (size_t i = 0; i < processes_len; i++) {
        left_mapped += process_reap(processes[i]);
    }

    PhysSnapshot after = phys_snapshot_after(context->allocator);

    report_phys("after_reap", after);
    report_kernel_stacks();
    qemu_test_check("thread_frames", left_mapped == 0 && programs_count() == 0 &&
                                         no_program_current() &&
                                         phys_snapshot_equal(after, baseline) &&
                                         cpu_read_cr3() == paging_kernel_space()->directory);
}

/*
 * The program makes every thread it has but the primary one, and the
 * controller only starts it: whatever the workers do, the process is over
 * once none of its threads can run. With EXIT_LAST the primary thread ends
 * first, through ExitThread, and the worker's return ends the process with
 * the worker's status.
 */
static void run_thread_api_checks(const SuiteContext *context, bool exit_last)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);

    scheduler_reset_stats();

    Win32Process *process = spawn_named(context, first_program);

    if (process == NULL) {
        qemu_test_check("thread_spawned", false);
        return;
    }

    Thread *primary = process_primary_thread(process);
    process_outcome_t outcome = process_start(process);

    inspect(process);
    qemu_test_check("thread_exited", outcome == ProcessExited);

    uint32_t status = process_exit_code();

    if (exit_last) {
        serial_write("DEBUG: status=");
        serial_write_hex8(status);
        serial_write(" primary=");
        serial_write_hex8(primary->exit_code);
        serial_putc('\n');

        qemu_test_check("thread_primary_ended", primary->state == ThreadTerminated &&
                                                    primary->returned &&
                                                    primary->exit_code == APP_THREADS_PRIMARY_EXIT);
        qemu_test_check("thread_last_status", APP_CHECKS_HAS_SIGNATURE(status) &&
                                                  APP_CHECKS_BITS(status) == APP_THREADS_CREATED);
    } else {
        report_status_checks(thread_checks, THREAD_CHECKS_LEN, status);
    }

    check_reaped(context, &process, 1, baseline);
}

/*
 * Runs a program that makes its own threads and reports every check in its
 * status, and reports them. The process is left for the caller to look at
 * and reap.
 */
static Win32Process *run_status_program(const SuiteContext *context, const StatusCheck *checks,
                                        size_t checks_len)
{
    scheduler_reset_stats();

    Win32Process *process = spawn_named(context, first_program);

    if (process == NULL) {
        qemu_test_check("thread_spawned", false);
        return NULL;
    }

    process_outcome_t outcome = process_start(process);

    inspect(process);
    qemu_test_check("thread_exited", outcome == ProcessExited);
    report_status_checks(checks, checks_len, process_exit_code());

    return process;
}

static const StatusCheck load_data_checks[] = {
    {"load_data_odd", APP_LOAD_DATA_ODD},
    {"load_data_freed", APP_LOAD_DATA_FREED},
    {"load_data_plain", APP_LOAD_DATA_PLAIN},
    {"load_data_file_handle", APP_LOAD_DATA_FILE_HANDLE},
};

#define LOAD_DATA_CHECKS_LEN (sizeof(load_data_checks) / sizeof(load_data_checks[0]))

static void run_load_data_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *process = run_status_program(context, load_data_checks, LOAD_DATA_CHECKS_LEN);

    if (process != NULL) {
        check_reaped(context, &process, 1, baseline);
    }
}

static void run_thread_tls_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *process = run_status_program(context, tls_checks, TLS_CHECKS_LEN);

    if (process != NULL) {
        check_reaped(context, &process, 1, baseline);
    }
}

#ifdef CONFIG_GUI
static const StatusCheck gui_create_checks[] = {
    {"gui_create_order", APP_GUI_CREATE_ORDER},
    {"gui_create_struct", APP_GUI_CREATE_STRUCT},
    {"gui_nccreate_refused", APP_GUI_NCCREATE_REFUSED},
    {"gui_create_failed", APP_GUI_CREATE_FAILED},
    {"gui_destroy_in_create", APP_GUI_DESTROY_IN_CREATE},
    {"gui_class_rules", APP_GUI_CLASS_RULES},
    {"gui_show", APP_GUI_SHOW},
    {"gui_title", APP_GUI_TITLE},
    {"gui_defaults", APP_GUI_DEFAULTS},
    {"gui_destroy", APP_GUI_DESTROY},
    {"gui_stale", APP_GUI_STALE},
    {"gui_close_destroys", APP_GUI_CLOSE_DESTROYS},
    {"gui_cursors", APP_GUI_CURSORS},
};

#define GUI_CREATE_CHECKS_LEN (sizeof(gui_create_checks) / sizeof(gui_create_checks[0]))

static const StatusCheck gui_class_module_checks[] = {
    {"class_module_both", APP_CLASS_MODULE_BOTH},
    {"class_module_own", APP_CLASS_MODULE_OWN},
    {"class_module_info", APP_CLASS_MODULE_INFO},
    {"class_module_global", APP_CLASS_MODULE_GLOBAL},
};

#define GUI_CLASS_MODULE_CHECKS_LEN                                                                \
    (sizeof(gui_class_module_checks) / sizeof(gui_class_module_checks[0]))

static const StatusCheck gui_message_checks[] = {
    {"gui_timer_ids", APP_GUI_TIMER_IDS},
    {"gui_posted_then_quit", APP_GUI_POSTED_THEN_QUIT},
    {"gui_timer_fires", APP_GUI_TIMER_FIRES},
    {"gui_timer_proc", APP_GUI_TIMER_PROC},
    {"gui_woken", APP_GUI_WOKEN},
    {"gui_refusals", APP_GUI_REFUSALS},
};

#define GUI_MESSAGE_CHECKS_LEN (sizeof(gui_message_checks) / sizeof(gui_message_checks[0]))

static const StatusCheck gui_edge_checks[] = {
    {"gui_edge_bad_msg", APP_GUI_EDGE_BAD_MSG},   {"gui_edge_painted", APP_GUI_EDGE_PAINTED},
    {"gui_edge_stale_dc", APP_GUI_EDGE_STALE_DC}, {"gui_edge_refused", APP_GUI_EDGE_REFUSED},
    {"gui_edge_outside", APP_GUI_EDGE_OUTSIDE},
};

#define GUI_EDGE_CHECKS_LEN (sizeof(gui_edge_checks) / sizeof(gui_edge_checks[0]))

static const StatusCheck gui_query_checks[] = {
    {"gui_query_capture", APP_GUI_QUERY_CAPTURE}, {"gui_query_map", APP_GUI_QUERY_MAP},
    {"gui_query_peek", APP_GUI_QUERY_PEEK},       {"gui_query_update", APP_GUI_QUERY_UPDATE},
    {"gui_query_class", APP_GUI_QUERY_CLASS},     {"gui_query_call", APP_GUI_QUERY_CALL},
    {"gui_query_names", APP_GUI_QUERY_NAMES},     {"gui_query_gdi", APP_GUI_QUERY_GDI},
};

#define GUI_QUERY_CHECKS_LEN (sizeof(gui_query_checks) / sizeof(gui_query_checks[0]))

static const StatusCheck gui_scroll_api_checks[] = {
    {"gui_scroll_defaults", APP_GUI_SCROLL_DEFAULTS},
    {"gui_scroll_rules", APP_GUI_SCROLL_RULES},
    {"gui_scroll_shown", APP_GUI_SCROLL_SHOWN},
    {"gui_scroll_enable", APP_GUI_SCROLL_ENABLE},
    {"gui_scroll_hits", APP_GUI_SCROLL_HITS},
    {"gui_scroll_refused", APP_GUI_SCROLL_REFUSED},
    {"gui_scroll_old_size", APP_GUI_SCROLL_OLD_SIZE},
};

#define GUI_SCROLL_API_CHECKS_LEN (sizeof(gui_scroll_api_checks) / sizeof(gui_scroll_api_checks[0]))

static const StatusCheck gui_about_checks[] = {
    {"gui_about_answer", APP_GUI_ABOUT_ANSWER},
    {"gui_about_escape", APP_GUI_ABOUT_ESCAPE},
    {"gui_about_enter", APP_GUI_ABOUT_ENTER},
    {"gui_about_owner", APP_GUI_ABOUT_OWNER},
    {"gui_about_dialog_class", APP_GUI_ABOUT_DIALOG_CLASS},
    {"gui_about_long_text", APP_GUI_ABOUT_LONG_TEXT},
    {"gui_about_icon", APP_GUI_ABOUT_ICON},
    {"gui_about_help_quiet", APP_GUI_ABOUT_HELP_QUIET},
    {"gui_about_help_shown", APP_GUI_ABOUT_HELP_SHOWN},
    {"gui_about_prefix", APP_GUI_ABOUT_PREFIX},
    {"gui_about_widest", APP_GUI_ABOUT_WIDEST},
    {"gui_about_save_prompt", APP_GUI_ABOUT_SAVE_PROMPT},
    {"gui_about_shell_box", APP_GUI_ABOUT_SHELL_BOX},
    {"gui_about_shell_escape", APP_GUI_ABOUT_SHELL_ESCAPE},
    {"gui_about_box_owned", APP_GUI_ABOUT_BOX_OWNED},
    {"gui_about_box_text", APP_GUI_ABOUT_BOX_TEXT},
};

#define GUI_ABOUT_CHECKS_LEN (sizeof(gui_about_checks) / sizeof(gui_about_checks[0]))

static const StatusCheck gui_string_checks[] = {
    {"user_strings_char_steps", APP_USER_STRINGS_CHAR_STEPS},
    {"user_strings_message_names", APP_USER_STRINGS_MESSAGE_NAMES},
    {"user_strings_wsprintf", APP_USER_STRINGS_WSPRINTF},
    {"user_strings_wvsprintf", APP_USER_STRINGS_WVSPRINTF},
    {"user_strings_last_error", APP_USER_STRINGS_LAST_ERROR},
    {"user_strings_stack_balance", APP_USER_STRINGS_STACK_BALANCE},
};

#define GUI_STRING_CHECKS_LEN (sizeof(gui_string_checks) / sizeof(gui_string_checks[0]))

static const StatusCheck gui_window_checks[] = {
    {"user_windows_longs", APP_USER_WINDOWS_LONGS},
    {"user_windows_subclass", APP_USER_WINDOWS_SUBCLASS},
    {"user_windows_items", APP_USER_WINDOWS_ITEMS},
    {"user_windows_points", APP_USER_WINDOWS_POINTS},
    {"user_windows_activation", APP_USER_WINDOWS_ACTIVATION},
    {"user_windows_tabs", APP_USER_WINDOWS_TABS},
    {"user_windows_end_dialog", APP_USER_WINDOWS_END_DIALOG},
    {"user_windows_queries", APP_USER_WINDOWS_QUERIES},
    {"user_windows_owned", APP_USER_WINDOWS_OWNED},
    {"user_windows_system_menu", APP_USER_WINDOWS_SYSTEM_MENU},
    {"user_windows_walk", APP_USER_WINDOWS_WALK},
    {"user_windows_nested", APP_USER_WINDOWS_NESTED},
};

#define GUI_WINDOW_CHECKS_LEN (sizeof(gui_window_checks) / sizeof(gui_window_checks[0]))

static const StatusCheck gui_dialog_key_checks[] = {
    {"dialog_keys_check", APP_GUI_DIALOG_KEYS_CHECK},
    {"dialog_keys_radio", APP_GUI_DIALOG_KEYS_RADIO},
    {"dialog_keys_label", APP_GUI_DIALOG_KEYS_LABEL},
    {"dialog_keys_disabled", APP_GUI_DIALOG_KEYS_DISABLED},
    {"dialog_keys_push", APP_GUI_DIALOG_KEYS_PUSH},
    {"dialog_keys_group", APP_GUI_DIALOG_KEYS_GROUP},
    {"dialog_keys_enter", APP_GUI_DIALOG_KEYS_ENTER},
};

#define GUI_DIALOG_KEY_CHECKS_LEN (sizeof(gui_dialog_key_checks) / sizeof(gui_dialog_key_checks[0]))

static const StatusCheck gui_system_menu_checks[] = {
    {"system_menu_caption", APP_SYSTEM_MENU_CAPTION},
    {"system_menu_icon", APP_SYSTEM_MENU_ICON},
    {"system_menu_close", APP_SYSTEM_MENU_CLOSE},
    {"system_menu_choice", APP_SYSTEM_MENU_CHOICE},
    {"system_menu_states", APP_SYSTEM_MENU_STATES},
    {"system_menu_keys", APP_SYSTEM_MENU_KEYS},
    {"system_menu_key_choice", APP_SYSTEM_MENU_KEY_CHOICE},
    {"system_menu_key_ends", APP_SYSTEM_MENU_KEY_ENDS},
    {"system_menu_key_move", APP_SYSTEM_MENU_KEY_MOVE},
    {"system_menu_key_size", APP_SYSTEM_MENU_KEY_SIZE},
    {"system_menu_popup_char", APP_SYSTEM_MENU_POPUP_CHAR},
    {"system_menu_own_popup", APP_SYSTEM_MENU_OWN_POPUP},
};

#define GUI_SYSTEM_MENU_CHECKS_LEN                                                                 \
    (sizeof(gui_system_menu_checks) / sizeof(gui_system_menu_checks[0]))

static const StatusCheck gui_right_click_checks[] = {
    {"right_click_right", APP_RIGHT_CLICK_RIGHT},
    {"right_click_middle", APP_RIGHT_CLICK_MIDDLE},
    {"right_click_key_state", APP_RIGHT_CLICK_KEY_STATE},
    {"right_click_double", APP_RIGHT_CLICK_DOUBLE},
    {"right_click_child", APP_RIGHT_CLICK_CHILD},
    {"right_click_non_client", APP_RIGHT_CLICK_NON_CLIENT},
    {"right_click_context", APP_RIGHT_CLICK_CONTEXT},
    {"right_click_context_child", APP_RIGHT_CLICK_CONTEXT_CHILD},
    {"right_click_context_only", APP_RIGHT_CLICK_CONTEXT_ONLY},
    {"right_click_context_keys", APP_RIGHT_CLICK_CONTEXT_KEYS},
    {"right_click_context_caption", APP_RIGHT_CLICK_CONTEXT_CAPTION},
    {"right_click_edit_undo", APP_RIGHT_CLICK_EDIT_UNDO},
};

#define GUI_RIGHT_CLICK_CHECKS_LEN                                                                 \
    (sizeof(gui_right_click_checks) / sizeof(gui_right_click_checks[0]))

static const StatusCheck gui_gdi_print_checks[] = {
    {"gdi_print_font", APP_GDI_PRINT_FONT},
    {"gdi_print_charset", APP_GDI_PRINT_CHARSET},
    {"gdi_print_mapping", APP_GDI_PRINT_MAPPING},
    {"gdi_print_printer", APP_GDI_PRINT_PRINTER},
    {"gdi_print_stack_balance", APP_GDI_PRINT_STACK_BALANCE},
    {"gdi_print_objects", APP_GDI_PRINT_OBJECTS},
};

#define GUI_GDI_PRINT_CHECKS_LEN (sizeof(gui_gdi_print_checks) / sizeof(gui_gdi_print_checks[0]))

static const StatusCheck gui_bitmap_checks[] = {
    {"bitmaps_memory_dc", APP_GUI_BITMAPS_MEMORY_DC},
    {"bitmaps_create", APP_GUI_BITMAPS_CREATE},
    {"bitmaps_draw", APP_GUI_BITMAPS_DRAW},
    {"bitmaps_blit", APP_GUI_BITMAPS_BLIT},
    {"bitmaps_section", APP_GUI_BITMAPS_SECTION},
    {"bitmaps_dibs", APP_GUI_BITMAPS_DIBS},
    {"bitmaps_brushes", APP_GUI_BITMAPS_BRUSHES},
    {"bitmaps_palette", APP_GUI_BITMAPS_PALETTE},
    {"bitmaps_limits", APP_GUI_BITMAPS_LIMITS},
    {"bitmaps_stack_balance", APP_GUI_BITMAPS_STACK_BALANCE},
    {"bitmaps_core", APP_GUI_BITMAPS_CORE},
    {"bitmaps_dib_parts", APP_GUI_BITMAPS_DIB_PARTS},
    {"bitmaps_from_itself", APP_GUI_BITMAPS_FROM_ITSELF},
    {"bitmaps_part_of_bits", APP_GUI_BITMAPS_PART_OF_BITS},
    {"bitmaps_tables", APP_GUI_BITMAPS_TABLES},
    {"bitmaps_small_box", APP_GUI_BITMAPS_SMALL_BOX},
};

#define GUI_BITMAP_CHECKS_LEN (sizeof(gui_bitmap_checks) / sizeof(gui_bitmap_checks[0]))

static const StatusCheck gui_region_checks[] = {
    {"regions_create", APP_GUI_REGIONS_CREATE},
    {"regions_data", APP_GUI_REGIONS_DATA},
    {"regions_combine", APP_GUI_REGIONS_COMBINE},
    {"regions_tests", APP_GUI_REGIONS_TESTS},
    {"regions_large", APP_GUI_REGIONS_LARGE},
    {"regions_objects", APP_GUI_REGIONS_OBJECTS},
    {"regions_stack_balance", APP_GUI_REGIONS_STACK_BALANCE},
};

#define GUI_REGION_CHECKS_LEN (sizeof(gui_region_checks) / sizeof(gui_region_checks[0]))

static const StatusCheck gui_dc_state_checks[] = {
    {"dc_state_levels", APP_GUI_DC_STATE_LEVELS},
    {"dc_state_origins", APP_GUI_DC_STATE_ORIGINS},
    {"dc_state_mixes", APP_GUI_DC_STATE_MIXES},
    {"dc_state_stack_balance", APP_GUI_DC_STATE_STACK_BALANCE},
};

#define GUI_DC_STATE_CHECKS_LEN (sizeof(gui_dc_state_checks) / sizeof(gui_dc_state_checks[0]))

static const StatusCheck gui_clip_checks[] = {
    {"clip_none", APP_GUI_CLIP_NONE},     {"clip_select", APP_GUI_CLIP_SELECT},
    {"clip_cut", APP_GUI_CLIP_CUT},       {"clip_null", APP_GUI_CLIP_NULL},
    {"clip_device", APP_GUI_CLIP_DEVICE}, {"clip_ellipse", APP_GUI_CLIP_ELLIPSE},
    {"clip_window", APP_GUI_CLIP_WINDOW}, {"clip_stack_balance", APP_GUI_CLIP_STACK_BALANCE},
};

#define GUI_CLIP_CHECKS_LEN (sizeof(gui_clip_checks) / sizeof(gui_clip_checks[0]))

static const StatusCheck gui_owed_meanwhile_checks[] = {
    {"owed_paint", APP_GUI_OWED_PAINT},         {"owed_apart", APP_GUI_OWED_APART},
    {"owed_show", APP_GUI_OWED_SHOW},           {"owed_frame", APP_GUI_OWED_FRAME},
    {"owed_size", APP_GUI_OWED_SIZE},           {"owed_uncovered", APP_GUI_OWED_UNCOVERED},
    {"owed_activated", APP_GUI_OWED_ACTIVATED}, {"owed_asked", APP_GUI_OWED_ASKED},
    {"owed_behind", APP_GUI_OWED_BEHIND},       {"owed_no_dc", APP_GUI_OWED_NO_DC},
    {"owed_gone", APP_GUI_OWED_GONE},
};

#define GUI_OWED_MEANWHILE_CHECKS_LEN                                                              \
    (sizeof(gui_owed_meanwhile_checks) / sizeof(gui_owed_meanwhile_checks[0]))

static const StatusCheck gui_saved_bits_controls_checks[] = {
    {"saved_bits_static", APP_SAVED_BITS_CONTROLS_STATIC},
    {"saved_bits_button", APP_SAVED_BITS_CONTROLS_BUTTON},
    {"saved_bits_listbox", APP_SAVED_BITS_CONTROLS_LISTBOX},
    {"saved_bits_combobox", APP_SAVED_BITS_CONTROLS_COMBOBOX},
    {"saved_bits_scrollbar", APP_SAVED_BITS_CONTROLS_SCROLLBAR},
    {"saved_bits_edit", APP_SAVED_BITS_CONTROLS_EDIT},
    {"saved_bits_memo", APP_SAVED_BITS_CONTROLS_MEMO},
};

#define GUI_SAVED_BITS_CONTROLS_CHECKS_LEN                                                         \
    (sizeof(gui_saved_bits_controls_checks) / sizeof(gui_saved_bits_controls_checks[0]))

static const StatusCheck gui_early_erase_checks[] = {
    {"early_refused", APP_GUI_EARLY_REFUSED}, {"early_unasked", APP_GUI_EARLY_UNASKED},
    {"early_inside", APP_GUI_EARLY_INSIDE},   {"early_menu", APP_GUI_EARLY_MENU},
    {"early_behind", APP_GUI_EARLY_BEHIND},   {"early_flat", APP_GUI_EARLY_FLAT},
};

#define GUI_EARLY_ERASE_CHECKS_LEN                                                                 \
    (sizeof(gui_early_erase_checks) / sizeof(gui_early_erase_checks[0]))

static const StatusCheck gui_update_checks[] = {
    {"update_two", APP_GUI_UPDATE_TWO},
    {"update_valid", APP_GUI_UPDATE_VALID},
    {"update_ellipse", APP_GUI_UPDATE_ELLIPSE},
    {"update_paint", APP_GUI_UPDATE_PAINT},
    {"update_erase", APP_GUI_UPDATE_ERASE},
    {"update_redraw", APP_GUI_UPDATE_REDRAW},
    {"update_scroll", APP_GUI_UPDATE_SCROLL},
    {"update_stack_balance", APP_GUI_UPDATE_STACK_BALANCE},
    {"update_children", APP_GUI_UPDATE_CHILDREN},
    {"update_covered", APP_GUI_UPDATE_COVERED},
    {"update_validated", APP_GUI_UPDATE_VALIDATED},
};

#define GUI_UPDATE_CHECKS_LEN (sizeof(gui_update_checks) / sizeof(gui_update_checks[0]))

/* ADR-284: window texts kept as long as Windows 95 keeps them (Q102WTXT). */
static const StatusCheck user_window_text_checks[] = {
    {"window_text_static", APP_WINDOW_TEXT_STATIC},
    {"window_text_button", APP_WINDOW_TEXT_BUTTON},
    {"window_text_top", APP_WINDOW_TEXT_TOP},
    {"window_text_low_word", APP_WINDOW_TEXT_LOW_WORD},
    {"window_text_store", APP_WINDOW_TEXT_STORE},
    {"window_text_edit", APP_WINDOW_TEXT_EDIT},
    {"window_text_multiline", APP_WINDOW_TEXT_MULTILINE},
    {"window_text_edit_long", APP_WINDOW_TEXT_EDIT_LONG},
};

#define USER_WINDOW_TEXT_CHECKS_LEN                                                                \
    (sizeof(user_window_text_checks) / sizeof(user_window_text_checks[0]))

/* ADR-284: a dialog template's long texts, whole, a WH_CBT hook's and past the payload too. */
static const StatusCheck user_dialog_long_text_checks[] = {
    {"dialog_long_texts", APP_DIALOG_LONG_TEXTS},
    {"dialog_long_past_payload", APP_DIALOG_LONG_PAST_PAYLOAD},
    {"dialog_long_hooked", APP_DIALOG_LONG_HOOKED},
    {"dialog_long_block_freed", APP_DIALOG_LONG_BLOCK_FREED},
};

#define USER_DIALOG_LONG_TEXT_CHECKS_LEN                                                           \
    (sizeof(user_dialog_long_text_checks) / sizeof(user_dialog_long_text_checks[0]))

/* ADR-285: GDI's text calls past 256 bytes. */
static const StatusCheck gui_text_long_checks[] = {
    {"text_long_extent", APP_TEXT_LONG_EXTENT},
    {"text_long_drawn", APP_TEXT_LONG_DRAWN},
    {"text_long_dx", APP_TEXT_LONG_DX},
    {"text_long_tabbed", APP_TEXT_LONG_TABBED},
    {"text_long_break_blank", APP_TEXT_LONG_BREAK_BLANK},
};

#define GUI_TEXT_LONG_CHECKS_LEN (sizeof(gui_text_long_checks) / sizeof(gui_text_long_checks[0]))

static const StatusCheck gui_font_checks[] = {
    {"fonts_create", APP_GUI_FONTS_CREATE},
    {"fonts_metrics", APP_GUI_FONTS_METRICS},
    {"fonts_extents", APP_GUI_FONTS_EXTENTS},
    {"fonts_mapping", APP_GUI_FONTS_MAPPING},
    {"fonts_draw", APP_GUI_FONTS_DRAW},
    {"fonts_align", APP_GUI_FONTS_ALIGN},
    {"fonts_ext_text", APP_GUI_FONTS_EXT_TEXT},
    {"fonts_enum", APP_GUI_FONTS_ENUM},
    {"fonts_enum_fonts", APP_GUI_FONTS_ENUM_FONTS},
    {"fonts_delete", APP_GUI_FONTS_DELETE},
    {"fonts_stock", APP_GUI_FONTS_STOCK},
    {"fonts_tabs", APP_GUI_FONTS_TABS},
    {"fonts_stack_balance", APP_GUI_FONTS_STACK_BALANCE},
};

#define GUI_FONT_CHECKS_LEN (sizeof(gui_font_checks) / sizeof(gui_font_checks[0]))

static const StatusCheck gui_gamegdi_checks[] = {
    {"gamegdi_information", APP_GUI_GAMEGDI_INFORMATION},
    {"gamegdi_origins", APP_GUI_GAMEGDI_ORIGINS},
    {"gamegdi_flash", APP_GUI_GAMEGDI_FLASH},
    {"gamegdi_dda", APP_GUI_GAMEGDI_DDA},
    {"gamegdi_stack_balance", APP_GUI_GAMEGDI_STACK_BALANCE},
    {"gamegdi_bitmaps", APP_GUI_GAMEGDI_BITMAPS},
};

#define GUI_GAMEGDI_CHECKS_LEN (sizeof(gui_gamegdi_checks) / sizeof(gui_gamegdi_checks[0]))

static const StatusCheck gui_icon_checks[] = {
    {"icons_system", APP_GUI_ICONS_SYSTEM},   {"icons_create", APP_GUI_ICONS_CREATE},
    {"icons_copy", APP_GUI_ICONS_COPY},       {"icons_load", APP_GUI_ICONS_LOAD},
    {"icons_destroy", APP_GUI_ICONS_DESTROY}, {"icons_class", APP_GUI_ICONS_CLASS},
    {"icons_draw", APP_GUI_ICONS_DRAW},       {"icons_stack_balance", APP_GUI_ICONS_STACK_BALANCE},
};

#define GUI_ICON_CHECKS_LEN (sizeof(gui_icon_checks) / sizeof(gui_icon_checks[0]))

static const StatusCheck gui_shell_checks[] = {
    {"shell_execute", APP_SHELL_EXECUTE},
    {"shell_accept", APP_SHELL_ACCEPT},
    {"shell_no_drop", APP_SHELL_NO_DROP},
    {"shell_stack_balance", APP_SHELL_STACK_BALANCE},
};

#define GUI_SHELL_CHECKS_LEN (sizeof(gui_shell_checks) / sizeof(gui_shell_checks[0]))

static const StatusCheck gui_comdlg_checks[] = {
    {"comdlg_cancelled", APP_COMDLG_CANCELLED},
    {"comdlg_find", APP_COMDLG_FIND},
    {"comdlg_title", APP_COMDLG_TITLE},
    {"comdlg_stack_balance", APP_COMDLG_STACK_BALANCE},
    {"comdlg_no_printer", APP_COMDLG_NO_PRINTER},
    {"comdlg_type_keys", APP_COMDLG_TYPE_KEYS},
    {"comdlg_hook_ends", APP_COMDLG_HOOK_ENDS},
    {"comdlg_font_faces", APP_COMDLG_FONT_FACES},
    {"comdlg_sample_framed", APP_COMDLG_SAMPLE_FRAMED},
    {"comdlg_ended_by_hook", APP_COMDLG_ENDED_BY_HOOK},
    {"comdlg_second_nul", APP_COMDLG_SECOND_NUL},
};

#define GUI_COMDLG_CHECKS_LEN (sizeof(gui_comdlg_checks) / sizeof(gui_comdlg_checks[0]))

static const StatusCheck gui_memo_checks[] = {
    {"memo_text", APP_MEMO_TEXT},
    {"memo_lines", APP_MEMO_LINES},
    {"memo_selection", APP_MEMO_SELECTION},
    {"memo_typing", APP_MEMO_TYPING},
    {"memo_flags", APP_MEMO_FLAGS},
    {"memo_font_rect", APP_MEMO_FONT_RECT},
    {"memo_format_lines", APP_MEMO_FORMAT_LINES},
    {"memo_bars", APP_MEMO_BARS},
    {"memo_many", APP_MEMO_MANY},
    {"memo_room", APP_MEMO_ROOM},
    {"memo_copy", APP_MEMO_COPY},
    {"memo_align", APP_MEMO_ALIGN},
    {"memo_told", APP_MEMO_TOLD},
    {"memo_short", APP_MEMO_SHORT},
};

#define GUI_MEMO_CHECKS_LEN (sizeof(gui_memo_checks) / sizeof(gui_memo_checks[0]))

/* One check to a line, in the order the program makes them; clang-format would pack them. */
/* clang-format off */
static const StatusCheck gui_memo_keys_checks[] = {
    {"memo_keys_type", APP_MEMO_KEYS_TYPE},
    {"memo_keys_delete", APP_MEMO_KEYS_DELETE},
    {"memo_keys_moves", APP_MEMO_KEYS_MOVES},
    {"memo_keys_words", APP_MEMO_KEYS_WORDS},
    {"memo_keys_shift", APP_MEMO_KEYS_SHIFT},
    {"memo_keys_pages", APP_MEMO_KEYS_PAGES},
    {"memo_keys_clipboard", APP_MEMO_KEYS_CLIPBOARD},
    {"memo_keys_undo", APP_MEMO_KEYS_UNDO},
    {"memo_keys_messages", APP_MEMO_KEYS_MESSAGES},
    {"memo_keys_draws", APP_MEMO_KEYS_DRAWS},
    {"memo_keys_scrolling", APP_MEMO_KEYS_SCROLLING},
};
/* clang-format on */

#define GUI_MEMO_KEYS_CHECKS_LEN (sizeof(gui_memo_keys_checks) / sizeof(gui_memo_keys_checks[0]))

static const StatusCheck gui_memo_mouse_checks[] = {
    {"memo_mouse_clicks", APP_MEMO_MOUSE_CLICKS},
    {"memo_mouse_drags", APP_MEMO_MOUSE_DRAGS},
    {"memo_mouse_double_clicks", APP_MEMO_MOUSE_DOUBLE_CLICKS},
    {"memo_mouse_timing", APP_MEMO_MOUSE_TIMING},
    {"memo_mouse_button", APP_MEMO_MOUSE_BUTTON},
    {"memo_mouse_caption", APP_MEMO_MOUSE_CAPTION},
};

#define GUI_MEMO_MOUSE_CHECKS_LEN (sizeof(gui_memo_mouse_checks) / sizeof(gui_memo_mouse_checks[0]))

static const StatusCheck gui_edit_readonly_checks[] = {
    {"edit_readonly_line", APP_EDIT_READONLY_LINE},
    {"edit_readonly_lines", APP_EDIT_READONLY_LINES},
    {"edit_readonly_program", APP_EDIT_READONLY_PROGRAM},
    {"edit_readonly_line_set", APP_EDIT_READONLY_LINE_SET},
    {"edit_readonly_lines_set", APP_EDIT_READONLY_LINES_SET},
    {"edit_readonly_menu", APP_EDIT_READONLY_MENU},
    {"edit_cut_uncopied", APP_EDIT_READONLY_CUT},
};

#define GUI_EDIT_READONLY_CHECKS_LEN                                                               \
    (sizeof(gui_edit_readonly_checks) / sizeof(gui_edit_readonly_checks[0]))

static const StatusCheck gui_uncover_checks[] = {
    {"gui_uncover_show_first", APP_GUI_UNCOVER_SHOW_FIRST},
    {"gui_uncover_show_second", APP_GUI_UNCOVER_SHOW_SECOND},
    {"gui_uncover_destroyed", APP_GUI_UNCOVER_DESTROYED},
    {"gui_uncover_moved_away", APP_GUI_UNCOVER_MOVED_AWAY},
    {"gui_uncover_moved_back", APP_GUI_UNCOVER_MOVED_BACK},
    {"gui_uncover_hidden", APP_GUI_UNCOVER_HIDDEN},
    {"gui_uncover_hidden_gone", APP_GUI_UNCOVER_HIDDEN_GONE},
};

#define GUI_UNCOVER_CHECKS_LEN (sizeof(gui_uncover_checks) / sizeof(gui_uncover_checks[0]))

/* One program, every rule it checks, and nothing of it left afterwards. */
static const StatusCheck gui_mouse_checks[] = {
    {"gui_mouse_absolute", APP_GUI_MOUSE_ABSOLUTE},
    {"gui_mouse_relative", APP_GUI_MOUSE_RELATIVE},
    {"gui_mouse_parentnotify", APP_GUI_MOUSE_PARENTNOTIFY},
    {"gui_mouse_activated", APP_GUI_MOUSE_ACTIVATED},
    {"gui_mouse_command", APP_GUI_MOUSE_COMMAND},
    {"gui_mouse_captured", APP_GUI_MOUSE_CAPTURED},
    {"gui_mouse_released_off", APP_GUI_MOUSE_RELEASED_OFF},
    {"gui_mouse_shift", APP_GUI_MOUSE_SHIFT},
    {"gui_mouse_through", APP_GUI_MOUSE_THROUGH},
    {"gui_mouse_press_first", APP_GUI_MOUSE_PRESS_FIRST},
};

#define GUI_MOUSE_CHECKS_LEN (sizeof(gui_mouse_checks) / sizeof(gui_mouse_checks[0]))

static const StatusCheck gui_keyboard_checks[] = {
    {"gui_keyboard_held", APP_GUI_KEYBOARD_HELD},
    {"gui_keyboard_released", APP_GUI_KEYBOARD_RELEASED},
    {"gui_keyboard_set", APP_GUI_KEYBOARD_SET},
    {"gui_keyboard_layout", APP_GUI_KEYBOARD_LAYOUT},
    {"gui_keyboard_map", APP_GUI_KEYBOARD_MAP},
    {"gui_keyboard_names", APP_GUI_KEYBOARD_NAMES},
    {"gui_keyboard_unwritable", APP_GUI_KEYBOARD_UNWRITABLE},
    {"gui_keyboard_stack_balance", APP_GUI_KEYBOARD_STACK_BALANCE},
};

#define GUI_KEYBOARD_CHECKS_LEN (sizeof(gui_keyboard_checks) / sizeof(gui_keyboard_checks[0]))

static const StatusCheck gui_notify_checks[] = {
    {"gui_notify_own", APP_GUI_NOTIFY_OWN},
    {"gui_notify_other", APP_GUI_NOTIFY_OTHER},
    {"gui_notify_not_a_window", APP_GUI_NOTIFY_NOT_A_WINDOW},
    {"gui_notify_last_error", APP_GUI_NOTIFY_LAST_ERROR},
    {"gui_notify_track_chosen", APP_GUI_NOTIFY_TRACK_CHOSEN},
    {"gui_notify_track_cancelled", APP_GUI_NOTIFY_TRACK_CANCELLED},
    {"gui_notify_track_returned", APP_GUI_NOTIFY_TRACK_RETURNED},
    {"gui_notify_stack_balance", APP_GUI_NOTIFY_STACK_BALANCE},
};

#define GUI_NOTIFY_CHECKS_LEN (sizeof(gui_notify_checks) / sizeof(gui_notify_checks[0]))

static const StatusCheck gui_drawtextex_checks[] = {
    {"gui_drawtextex_calc", APP_GUI_DRAWTEXTEX_CALC},
    {"gui_drawtextex_draw", APP_GUI_DRAWTEXTEX_DRAW},
    {"gui_drawtextex_plain", APP_GUI_DRAWTEXTEX_PLAIN},
    {"gui_drawtextex_unreadable", APP_GUI_DRAWTEXTEX_UNREADABLE},
    {"gui_drawtextex_stack_balance", APP_GUI_DRAWTEXTEX_STACK_BALANCE},
};

#define GUI_DRAWTEXTEX_CHECKS_LEN (sizeof(gui_drawtextex_checks) / sizeof(gui_drawtextex_checks[0]))

static const StatusCheck gui_hooks_checks[] = {
    {"gui_hooks_measured", APP_GUI_HOOKS_MEASURED},
    {"gui_hooks_chain", APP_GUI_HOOKS_CHAIN},
    {"gui_hooks_chain_end", APP_GUI_HOOKS_CHAIN_END},
    {"gui_hooks_system_first", APP_GUI_HOOKS_SYSTEM_FIRST},
    {"gui_hooks_refused", APP_GUI_HOOKS_REFUSED},
    {"gui_hooks_stack_balance", APP_GUI_HOOKS_STACK_BALANCE},
};

#define GUI_HOOKS_CHECKS_LEN (sizeof(gui_hooks_checks) / sizeof(gui_hooks_checks[0]))

static const StatusCheck gui_hooks_cbt_checks[] = {
    {"gui_cbt_create_first", APP_GUI_CBT_CREATE_FIRST},
    {"gui_cbt_create_struct", APP_GUI_CBT_CREATE_STRUCT},
    {"gui_cbt_destroy", APP_GUI_CBT_DESTROY},
    {"gui_cbt_subclass", APP_GUI_CBT_SUBCLASS},
    {"gui_cbt_create_refused", APP_GUI_CBT_CREATE_REFUSED},
    {"gui_cbt_destroy_refused", APP_GUI_CBT_DESTROY_REFUSED},
    {"gui_cbt_chain", APP_GUI_CBT_CHAIN},
    {"gui_cbt_every_thread", APP_GUI_CBT_EVERY_THREAD},
    {"gui_cbt_stack_balance", APP_GUI_CBT_STACK_BALANCE},
    {"gui_cbt_activate", APP_GUI_CBT_ACTIVATE},
    {"gui_cbt_focus", APP_GUI_CBT_FOCUS},
    {"gui_cbt_minmax", APP_GUI_CBT_MINMAX},
    {"gui_cbt_syscommand", APP_GUI_CBT_SYSCOMMAND},
    {"gui_cbt_movesize", APP_GUI_CBT_MOVESIZE},
    {"gui_cbt_caption", APP_GUI_CBT_CAPTION},
    {"gui_cbt_box", APP_GUI_CBT_BOX},
};

#define GUI_HOOKS_CBT_CHECKS_LEN (sizeof(gui_hooks_cbt_checks) / sizeof(gui_hooks_cbt_checks[0]))

static const StatusCheck gui_user_text_checks[] = {
    {"gui_utext_lower_buff", APP_GUI_UTEXT_LOWER_BUFF},
    {"gui_utext_oem_to_char", APP_GUI_UTEXT_OEM_TO_CHAR},
    {"gui_utext_tabbed_extent", APP_GUI_UTEXT_TABBED_EXTENT},
    {"gui_utext_copy_table", APP_GUI_UTEXT_COPY_TABLE},
    {"gui_utext_stack_balance", APP_GUI_UTEXT_STACK_BALANCE},
    {"gui_utext_create_table", APP_GUI_UTEXT_CREATE_TABLE},
};

#define GUI_USER_TEXT_CHECKS_LEN (sizeof(gui_user_text_checks) / sizeof(gui_user_text_checks[0]))

static const StatusCheck gui_user_queue_checks[] = {
    {"gui_uqueue_post_thread", APP_GUI_UQUEUE_POST_THREAD},
    {"gui_uqueue_wait_message", APP_GUI_UQUEUE_WAIT_MESSAGE},
    {"gui_uqueue_set_queue", APP_GUI_UQUEUE_SET_QUEUE},
    {"gui_uqueue_dde_reuse", APP_GUI_UQUEUE_DDE_REUSE},
    {"gui_uqueue_stack_balance", APP_GUI_UQUEUE_STACK_BALANCE},
};

#define GUI_USER_QUEUE_CHECKS_LEN (sizeof(gui_user_queue_checks) / sizeof(gui_user_queue_checks[0]))

static const StatusCheck gui_user_windows_checks[] = {
    {"gui_uwin_owned_popups", APP_GUI_UWIN_OWNED_POPUPS},
    {"gui_uwin_clip_cursor", APP_GUI_UWIN_CLIP_CURSOR},
    {"gui_uwin_stack_balance", APP_GUI_UWIN_STACK_BALANCE},
};

#define GUI_USER_WINDOWS_CHECKS_LEN                                                                \
    (sizeof(gui_user_windows_checks) / sizeof(gui_user_windows_checks[0]))

static const StatusCheck gui_palette_checks[] = {
    {"gui_pal_create", APP_GUI_PAL_CREATE},
    {"gui_pal_set", APP_GUI_PAL_SET},
    {"gui_pal_resize", APP_GUI_PAL_RESIZE},
    {"gui_pal_nearest", APP_GUI_PAL_NEAREST},
    {"gui_pal_index_color", APP_GUI_PAL_INDEX_COLOR},
    {"gui_pal_stack_balance", APP_GUI_PAL_STACK_BALANCE},
    {"gui_pal_animate", APP_GUI_PAL_ANIMATE},
};

#define GUI_PALETTE_CHECKS_LEN (sizeof(gui_palette_checks) / sizeof(gui_palette_checks[0]))

static const StatusCheck gui_gdi_paint_checks[] = {
    {"gui_gdip_stack_balance", APP_GUI_GDIP_STACK_BALANCE},
    {"gui_gdip_dibitmap", APP_GUI_GDIP_DIBITMAP},
    {"gui_gdip_dibitmap_mono", APP_GUI_GDIP_DIBITMAP_MONO},
    {"gui_gdip_polyline", APP_GUI_GDIP_POLYLINE},
    {"gui_gdip_polyline_to", APP_GUI_GDIP_POLYLINE_TO},
    {"gui_gdip_polyline_many", APP_GUI_GDIP_POLYLINE_MANY},
    {"gui_gdip_fill_mode", APP_GUI_GDIP_FILL_MODE},
    {"gui_gdip_winding", APP_GUI_GDIP_WINDING},
    {"gui_gdip_polygon_region", APP_GUI_GDIP_POLYGON_REGION},
    {"gui_gdip_ext_clip", APP_GUI_GDIP_EXT_CLIP},
    {"gui_gdip_round_rect", APP_GUI_GDIP_ROUND_RECT},
    {"gui_gdip_bezier", APP_GUI_GDIP_BEZIER},
    {"gui_gdip_bezier_to", APP_GUI_GDIP_BEZIER_TO},
    {"gui_gdip_flood_surface", APP_GUI_GDIP_FLOOD_SURFACE},
    {"gui_gdip_flood_border", APP_GUI_GDIP_FLOOD_BORDER},
    {"gui_gdip_in_place", APP_GUI_GDIP_IN_PLACE},
};

#define GUI_GDI_PAINT_CHECKS_LEN (sizeof(gui_gdi_paint_checks) / sizeof(gui_gdi_paint_checks[0]))

static const StatusCheck gui_gdi_state_checks[] = {
    {"gui_gdis_stack_balance", APP_GUI_GDIS_STACK_BALANCE},
    {"gui_gdis_ext_pen", APP_GUI_GDIS_EXT_PEN},
    {"gui_gdis_arc_direction", APP_GUI_GDIS_ARC_DIRECTION},
    {"gui_gdis_stubs", APP_GUI_GDIS_STUBS},
    {"gui_gdis_clip_path", APP_GUI_GDIS_CLIP_PATH},
    {"gui_gdis_mapping", APP_GUI_GDIS_MAPPING},
    {"gui_gdis_char_extra", APP_GUI_GDIS_CHAR_EXTRA},
    {"gui_gdis_justification", APP_GUI_GDIS_JUSTIFICATION},
    {"gui_gdis_mapper_escape", APP_GUI_GDIS_MAPPER_ESCAPE},
    {"gui_gdis_enum_fonts", APP_GUI_GDIS_ENUM_FONTS},
    {"gui_gdis_fill_section", APP_GUI_GDIS_FILL_SECTION},
    {"gui_gdis_display_dc", APP_GUI_GDIS_DISPLAY_DC},
    {"gui_gdis_dib_into_mono", APP_GUI_GDIS_DIB_INTO_MONO},
    {"gui_gdis_fill_around", APP_GUI_GDIS_FILL_AROUND},
    {"gui_gdis_fill_comb", APP_GUI_GDIS_FILL_COMB},
    {"gui_gdis_mono_rules", APP_GUI_GDIS_MONO_RULES},
};

#define GUI_GDI_STATE_CHECKS_LEN (sizeof(gui_gdi_state_checks) / sizeof(gui_gdi_state_checks[0]))

static const StatusCheck gui_section_checks[] = {
    {"gui_section_stack_balance", APP_GUI_SECTION_STACK_BALANCE},
    {"gui_section_sweep", APP_GUI_SECTION_SWEEP},
    {"gui_section_loop", APP_GUI_SECTION_LOOP},
    {"gui_section_after_draw", APP_GUI_SECTION_AFTER_DRAW},
    {"gui_section_protect", APP_GUI_SECTION_PROTECT},
    {"gui_section_gray", APP_GUI_SECTION_GRAY},
    {"gui_section_table0", APP_GUI_SECTION_TABLE0},
    {"gui_section_table_change", APP_GUI_SECTION_TABLE_CHANGE},
    {"gui_section_own_colours", APP_GUI_SECTION_OWN_COLOURS},
};

#define GUI_SECTION_CHECKS_LEN (sizeof(gui_section_checks) / sizeof(gui_section_checks[0]))

static const StatusCheck gui_items_across_checks[] = {
    {"gui_items_text", APP_GUI_ITEMS_TEXT},     {"gui_items_check", APP_GUI_ITEMS_CHECK},
    {"gui_items_send", APP_GUI_ITEMS_SEND},     {"gui_items_title", APP_GUI_ITEMS_TITLE},
    {"gui_items_closed", APP_GUI_ITEMS_CLOSED}, {"gui_items_int", APP_GUI_ITEMS_INT},
};

#define GUI_ITEMS_ACROSS_CHECKS_LEN                                                                \
    (sizeof(gui_items_across_checks) / sizeof(gui_items_across_checks[0]))

static const StatusCheck gui_section_cost_checks[] = {
    {"gui_section_stack_balance", APP_GUI_SECTION_STACK_BALANCE},
    {"gui_section_white", APP_GUI_SECTION_WHITE},
    {"gui_section_lines", APP_GUI_SECTION_LINES},
    {"gui_section_set", APP_GUI_SECTION_SET},
    {"gui_section_seen", APP_GUI_SECTION_SEEN},
};

#define GUI_SECTION_COST_CHECKS_LEN                                                                \
    (sizeof(gui_section_cost_checks) / sizeof(gui_section_cost_checks[0]))

static const StatusCheck gui_metafile_checks[] = {
    {"gui_meta_stack_balance", APP_GUI_META_STACK_BALANCE},
    {"gui_meta_recorded", APP_GUI_META_RECORDED},
    {"gui_meta_closed", APP_GUI_META_CLOSED},
    {"gui_meta_enumerated", APP_GUI_META_ENUMERATED},
    {"gui_meta_stopped", APP_GUI_META_STOPPED},
    {"gui_meta_played", APP_GUI_META_PLAYED},
    {"gui_meta_copied", APP_GUI_META_COPIED},
    {"gui_meta_record", APP_GUI_META_RECORD},
    {"gui_meta_dropped", APP_GUI_META_DROPPED},
    {"gui_meta_colours", APP_GUI_META_COLOURS},
};

#define GUI_METAFILE_CHECKS_LEN (sizeof(gui_metafile_checks) / sizeof(gui_metafile_checks[0]))

static const StatusCheck gui_gray_checks[] = {
    {"gui_gray_measured", APP_GUI_GRAY_MEASURED},
    {"gui_gray_brush", APP_GUI_GRAY_BRUSH},
    {"gui_gray_answer", APP_GUI_GRAY_ANSWER},
    {"gui_gray_stack_balance", APP_GUI_GRAY_STACK_BALANCE},
};

#define GUI_GRAY_CHECKS_LEN (sizeof(gui_gray_checks) / sizeof(gui_gray_checks[0]))

static const StatusCheck gui_hide_rules_checks[] = {
    {"gui_hide_static_erase", APP_GUI_HIDE_STATIC_ERASE},
    {"gui_hide_flags", APP_GUI_HIDE_FLAGS},
    {"gui_hide_size_once", APP_GUI_HIDE_SIZE_ONCE},
};

#define GUI_HIDE_RULES_CHECKS_LEN (sizeof(gui_hide_rules_checks) / sizeof(gui_hide_rules_checks[0]))

static const StatusCheck gui_arc_checks[] = {
    {"gui_arc_upper_half", APP_GUI_ARC_UPPER_HALF},
    {"gui_arc_polygon_refused", APP_GUI_ARC_POLYGON_REFUSED},
    {"gui_arc_owner", APP_GUI_ARC_OWNER},
};

#define GUI_ARC_CHECKS_LEN (sizeof(gui_arc_checks) / sizeof(gui_arc_checks[0]))

static const StatusCheck gui_metafile_text_checks[] = {
    {"gui_meta_text_records", APP_GUI_META_TEXT_RECORDS},
    {"gui_meta_text_slots", APP_GUI_META_TEXT_SLOTS},
    {"gui_meta_text_played", APP_GUI_META_TEXT_PLAYED},
    {"gui_meta_text_enumerated", APP_GUI_META_TEXT_ENUMERATED},
};

#define GUI_METAFILE_TEXT_CHECKS_LEN                                                               \
    (sizeof(gui_metafile_text_checks) / sizeof(gui_metafile_text_checks[0]))

static const StatusCheck gui_edit_scroll_checks[] = {
    {"gui_edit_scroll_paste", APP_GUI_EDIT_SCROLL_PASTE},
    {"gui_edit_scroll_click", APP_GUI_EDIT_SCROLL_CLICK},
    {"gui_edit_scroll_asked", APP_GUI_EDIT_SCROLL_ASKED},
    {"gui_edit_scroll_highlight", APP_GUI_EDIT_SCROLL_HIGHLIGHT},
    {"gui_edit_scroll_undo", APP_GUI_EDIT_SCROLL_UNDO},
    {"gui_edit_scroll_word", APP_GUI_EDIT_SCROLL_WORD},
    {"gui_edit_scroll_setsel", APP_GUI_EDIT_SCROLL_SETSEL},
    {"gui_edit_scroll_key", APP_GUI_EDIT_SCROLL_KEY},
    {"gui_edit_scroll_whole", APP_GUI_EDIT_SCROLL_WHOLE},
    {"gui_edit_scroll_longer", APP_GUI_EDIT_SCROLL_LONGER},
    {"gui_edit_scroll_stays", APP_GUI_EDIT_SCROLL_STAYS},
    {"gui_edit_scroll_limit", APP_GUI_EDIT_SCROLL_LIMIT},
};

#define GUI_EDIT_SCROLL_CHECKS_LEN                                                                 \
    (sizeof(gui_edit_scroll_checks) / sizeof(gui_edit_scroll_checks[0]))

static const StatusCheck gui_edit_select_checks[] = {
    {"gui_edit_select_end", APP_GUI_EDIT_SELECT_END},
    {"gui_edit_select_left", APP_GUI_EDIT_SELECT_LEFT},
    {"gui_edit_select_right", APP_GUI_EDIT_SELECT_RIGHT},
    {"gui_edit_select_home", APP_GUI_EDIT_SELECT_HOME},
    {"gui_edit_select_word", APP_GUI_EDIT_SELECT_WORD},
    {"gui_edit_select_replace", APP_GUI_EDIT_SELECT_REPLACE},
    {"gui_edit_select_from_end", APP_GUI_EDIT_SELECT_FROM_END},
    {"gui_edit_select_from_start", APP_GUI_EDIT_SELECT_FROM_START},
    {"gui_edit_select_at_the_edges", APP_GUI_EDIT_SELECT_AT_THE_EDGES},
    {"gui_edit_select_up_down", APP_GUI_EDIT_SELECT_UP_DOWN},
    {"gui_edit_select_up_down_shift", APP_GUI_EDIT_SELECT_UP_DOWN_SHIFT},
    {"gui_edit_select_by_program", APP_GUI_EDIT_SELECT_BY_PROGRAM},
};

#define GUI_EDIT_SELECT_CHECKS_LEN                                                                 \
    (sizeof(gui_edit_select_checks) / sizeof(gui_edit_select_checks[0]))

static const StatusCheck gui_combo_simple_checks[] = {
    {"gui_combo_simple_made", APP_GUI_COMBO_SIMPLE_MADE},
    {"gui_combo_simple_taller", APP_GUI_COMBO_SIMPLE_TALLER},
    {"gui_combo_simple_shorter", APP_GUI_COMBO_SIMPLE_SHORTER},
    {"gui_combo_simple_wider", APP_GUI_COMBO_SIMPLE_WIDER},
    {"gui_combo_simple_not_cut", APP_GUI_COMBO_SIMPLE_NOT_CUT},
};

#define GUI_COMBO_SIMPLE_CHECKS_LEN                                                                \
    (sizeof(gui_combo_simple_checks) / sizeof(gui_combo_simple_checks[0]))

static const StatusCheck gui_scrollbar_brush_checks[] = {
    {"gui_scrollbar_brush_none", APP_GUI_SCROLLBAR_BRUSH_NONE},
    {"gui_scrollbar_brush_number", APP_GUI_SCROLLBAR_BRUSH_NUMBER},
    {"gui_scrollbar_brush_white", APP_GUI_SCROLLBAR_BRUSH_WHITE},
    {"gui_scrollbar_brush_highlight", APP_GUI_SCROLLBAR_BRUSH_HIGHLIGHT},
    {"gui_scrollbar_brush_derived", APP_GUI_SCROLLBAR_BRUSH_DERIVED},
};

#define GUI_SCROLLBAR_BRUSH_CHECKS_LEN                                                             \
    (sizeof(gui_scrollbar_brush_checks) / sizeof(gui_scrollbar_brush_checks[0]))

static const StatusCheck gui_made_text_checks[] = {
    {"gui_made_text_push", APP_GUI_MADE_TEXT_PUSH},
    {"gui_made_text_lines", APP_GUI_MADE_TEXT_LINES},
    {"gui_made_text_grayed", APP_GUI_MADE_TEXT_GRAYED},
    {"gui_made_text_check", APP_GUI_MADE_TEXT_CHECK},
    {"gui_made_text_group", APP_GUI_MADE_TEXT_GROUP},
    {"gui_made_text_static", APP_GUI_MADE_TEXT_STATIC},
    {"gui_made_text_measured", APP_GUI_MADE_TEXT_MEASURED},
};

#define GUI_MADE_TEXT_CHECKS_LEN (sizeof(gui_made_text_checks) / sizeof(gui_made_text_checks[0]))

static const StatusCheck gui_list_many_checks[] = {
    {"gui_list_many_added", APP_GUI_LIST_MANY_ADDED},
    {"gui_list_many_text", APP_GUI_LIST_MANY_TEXT},
    {"gui_list_many_selected", APP_GUI_LIST_MANY_SELECTED},
    {"gui_list_many_combo", APP_GUI_LIST_MANY_COMBO},
    {"gui_list_many_emptied", APP_GUI_LIST_MANY_EMPTIED},
};

#define GUI_LIST_MANY_CHECKS_LEN (sizeof(gui_list_many_checks) / sizeof(gui_list_many_checks[0]))

static const StatusCheck gui_listbox_tabs_checks[] = {
    {"gui_listbox_tabs_default", APP_GUI_LISTBOX_TABS_DEFAULT},
    {"gui_listbox_tabs_set", APP_GUI_LISTBOX_TABS_SET},
    {"gui_listbox_tabs_past", APP_GUI_LISTBOX_TABS_PAST},
    {"gui_listbox_tabs_plain", APP_GUI_LISTBOX_TABS_PLAIN},
};

#define GUI_LISTBOX_TABS_CHECKS_LEN                                                                \
    (sizeof(gui_listbox_tabs_checks) / sizeof(gui_listbox_tabs_checks[0]))

static const StatusCheck gui_list_heights_checks[] = {
    {"gui_list_heights_plain", APP_GUI_LIST_HEIGHTS_PLAIN},
    {"gui_list_heights_variable", APP_GUI_LIST_HEIGHTS_VARIABLE},
    {"gui_list_heights_wanted", APP_GUI_LIST_HEIGHTS_WANTED},
};

#define GUI_LIST_HEIGHTS_CHECKS_LEN                                                                \
    (sizeof(gui_list_heights_checks) / sizeof(gui_list_heights_checks[0]))

static const StatusCheck gui_many_dcs_checks[] = {
    {"gui_many_dcs_memory", APP_GUI_MANY_DCS_MEMORY},
    {"gui_many_dcs_window", APP_GUI_MANY_DCS_WINDOW},
    {"gui_many_dcs_select", APP_GUI_MANY_DCS_SELECT},
    {"gui_many_dcs_levels", APP_GUI_MANY_DCS_LEVELS},
    {"gui_many_dcs_deleted", APP_GUI_MANY_DCS_DELETED},
};

#define GUI_MANY_DCS_CHECKS_LEN (sizeof(gui_many_dcs_checks) / sizeof(gui_many_dcs_checks[0]))

static const StatusCheck gui_mapped_copy_checks[] = {
    {"gui_mapped_copy_picture", APP_GUI_MAPPED_COPY_PICTURE},
    {"gui_mapped_copy_source", APP_GUI_MAPPED_COPY_SOURCE},
    {"gui_mapped_copy_across", APP_GUI_MAPPED_COPY_ACROSS},
};

#define GUI_MAPPED_COPY_CHECKS_LEN                                                                 \
    (sizeof(gui_mapped_copy_checks) / sizeof(gui_mapped_copy_checks[0]))

static const StatusCheck gui_combo_owner_checks[] = {
    {"gui_combo_owner_list_field", APP_GUI_COMBO_OWNER_LIST_FIELD},
    {"gui_combo_owner_edit_field", APP_GUI_COMBO_OWNER_EDIT_FIELD},
    {"gui_combo_owner_rows", APP_GUI_COMBO_OWNER_ROWS},
    {"gui_combo_owner_text", APP_GUI_COMBO_OWNER_TEXT},
};

#define GUI_COMBO_OWNER_CHECKS_LEN                                                                 \
    (sizeof(gui_combo_owner_checks) / sizeof(gui_combo_owner_checks[0]))

static const StatusCheck gui_wordpad_user_checks[] = {
    {"gui_wordpad_user_oem", APP_GUI_WORDPAD_USER_OEM},
    {"gui_wordpad_user_extra", APP_GUI_WORDPAD_USER_EXTRA},
    {"gui_wordpad_user_unregister", APP_GUI_WORDPAD_USER_UNREGISTER},
    {"gui_wordpad_user_words", APP_GUI_WORDPAD_USER_WORDS},
    {"gui_wordpad_user_scroll", APP_GUI_WORDPAD_USER_SCROLL},
    {"gui_wordpad_user_layouts", APP_GUI_WORDPAD_USER_LAYOUTS},
};

#define GUI_WORDPAD_USER_CHECKS_LEN                                                                \
    (sizeof(gui_wordpad_user_checks) / sizeof(gui_wordpad_user_checks[0]))

static const StatusCheck gui_wordpad_gdi_checks[] = {
    {"gui_wordpad_gdi_invert", APP_GUI_WORDPAD_GDI_INVERT},
    {"gui_wordpad_gdi_bits", APP_GUI_WORDPAD_GDI_BITS},
    {"gui_wordpad_gdi_measures", APP_GUI_WORDPAD_GDI_MEASURES},
    {"gui_wordpad_gdi_charsets", APP_GUI_WORDPAD_GDI_CHARSETS},
    {"gui_wordpad_gdi_update", APP_GUI_WORDPAD_GDI_UPDATE},
    {"gui_wordpad_gdi_ordered", APP_GUI_WORDPAD_GDI_ORDERED},
};

#define GUI_WORDPAD_GDI_CHECKS_LEN                                                                 \
    (sizeof(gui_wordpad_gdi_checks) / sizeof(gui_wordpad_gdi_checks[0]))

static const StatusCheck gui_clip_viewer_checks[] = {
    {"gui_clip_viewer_joined", APP_GUI_CLIP_VIEWER_JOINED},
    {"gui_clip_viewer_changed", APP_GUI_CLIP_VIEWER_CHANGED},
    {"gui_clip_viewer_left", APP_GUI_CLIP_VIEWER_LEFT},
};

#define GUI_CLIP_VIEWER_CHECKS_LEN                                                                 \
    (sizeof(gui_clip_viewer_checks) / sizeof(gui_clip_viewer_checks[0]))

static const StatusCheck gui_loop_filters_checks[] = {
    {"gui_loops_menu", APP_GUI_LOOPS_MENU},
    {"gui_loops_message_box", APP_GUI_LOOPS_MESSAGE_BOX},
    {"gui_loops_move", APP_GUI_LOOPS_MOVE},
    {"gui_loops_dialog", APP_GUI_LOOPS_DIALOG},
    {"gui_loops_unhooked", APP_GUI_LOOPS_UNHOOKED},
};

#define GUI_LOOP_FILTERS_CHECKS_LEN                                                                \
    (sizeof(gui_loop_filters_checks) / sizeof(gui_loop_filters_checks[0]))

static const StatusCheck gui_box_init_checks[] = {
    {"gui_box_init_told", APP_GUI_BOX_INIT_TOLD},
    {"gui_box_init_owner", APP_GUI_BOX_INIT_OWNER},
    {"gui_box_init_centred", APP_GUI_BOX_INIT_CENTRED},
    {"gui_box_init_answered", APP_GUI_BOX_INIT_ANSWERED},
    {"gui_box_init_color_shown", APP_GUI_BOX_INIT_COLOR_SHOWN},
    {"gui_box_init_open_shown", APP_GUI_BOX_INIT_OPEN_SHOWN},
    {"gui_box_init_font_hidden", APP_GUI_BOX_INIT_FONT_HIDDEN},
    {"gui_box_init_color_opened", APP_GUI_BOX_INIT_COLOR_OPENED},
};

#define GUI_BOX_INIT_CHECKS_LEN (sizeof(gui_box_init_checks) / sizeof(gui_box_init_checks[0]))

static const StatusCheck gui_dialog_focus_checks[] = {
    {"gui_dialog_focus_quiet", APP_GUI_DIALOG_FOCUS_QUIET},
    {"gui_dialog_focus_first", APP_GUI_DIALOG_FOCUS_FIRST},
    {"gui_dialog_focus_asked", APP_GUI_DIALOG_FOCUS_ASKED},
    {"gui_dialog_focus_told", APP_GUI_DIALOG_FOCUS_TOLD},
    {"gui_dialog_focus_modeless", APP_GUI_DIALOG_FOCUS_MODELESS},
    {"gui_dialog_focus_passed", APP_GUI_DIALOG_FOCUS_PASSED},
};

#define GUI_DIALOG_FOCUS_CHECKS_LEN                                                                \
    (sizeof(gui_dialog_focus_checks) / sizeof(gui_dialog_focus_checks[0]))

static const StatusCheck gui_child_order_checks[] = {
    {"gui_child_order_made", APP_GUI_CHILD_ORDER_MADE},
    {"gui_child_order_lowered", APP_GUI_CHILD_ORDER_LOWERED},
    {"gui_child_order_shown", APP_GUI_CHILD_ORDER_SHOWN},
};

#define GUI_CHILD_ORDER_CHECKS_LEN                                                                 \
    (sizeof(gui_child_order_checks) / sizeof(gui_child_order_checks[0]))

static const StatusCheck gui_caption_icon_checks[] = {
    {"gui_caption_icon_class", APP_GUI_CAPTION_ICON_CLASS},
    {"gui_caption_icon_big", APP_GUI_CAPTION_ICON_BIG},
    {"gui_caption_icon_asked", APP_GUI_CAPTION_ICON_ASKED},
    {"gui_caption_icon_small", APP_GUI_CAPTION_ICON_SMALL},
    {"gui_caption_icon_beside", APP_GUI_CAPTION_ICON_BESIDE},
    {"gui_caption_icon_modal", APP_GUI_CAPTION_ICON_MODAL},
    {"gui_caption_icon_modal_given", APP_GUI_CAPTION_ICON_MODAL_GIVEN},
    {"gui_caption_icon_modal_taken", APP_GUI_CAPTION_ICON_MODAL_TAKEN},
    {"gui_caption_icon_modal_class", APP_GUI_CAPTION_ICON_MODAL_CLASS},
};

#define GUI_CAPTION_ICON_CHECKS_LEN                                                                \
    (sizeof(gui_caption_icon_checks) / sizeof(gui_caption_icon_checks[0]))

static const StatusCheck gui_system_colors_checks[] = {
    {"system_colors_set", APP_SYSTEM_COLORS_SET},
    {"system_colors_told", APP_SYSTEM_COLORS_TOLD},
    {"system_colors_drawn", APP_SYSTEM_COLORS_DRAWN},
    {"system_colors_same", APP_SYSTEM_COLORS_SAME},
    {"system_colors_past", APP_SYSTEM_COLORS_PAST},
    {"system_colors_unread", APP_SYSTEM_COLORS_UNREAD},
    {"system_colors_kept", APP_SYSTEM_COLORS_KEPT},
    {"system_colors_stack_balance", APP_SYSTEM_COLORS_STACK_BALANCE},
};

#define GUI_SYSTEM_COLORS_CHECKS_LEN                                                               \
    (sizeof(gui_system_colors_checks) / sizeof(gui_system_colors_checks[0]))

static const StatusCheck gui_draw_caption_checks[] = {
    {"draw_caption_button", APP_DRAW_CAPTION_BUTTON},
    {"draw_caption_pushed", APP_DRAW_CAPTION_PUSHED},
    {"draw_caption_parts", APP_DRAW_CAPTION_PARTS},
    {"draw_caption_bare", APP_DRAW_CAPTION_BARE},
    {"draw_caption_cut", APP_DRAW_CAPTION_CUT},
    {"draw_caption_given", APP_DRAW_CAPTION_GIVEN},
    {"draw_caption_dc", APP_DRAW_CAPTION_DC},
    {"draw_caption_own", APP_DRAW_CAPTION_OWN},
    {"draw_caption_title", APP_DRAW_CAPTION_TITLE},
    {"draw_caption_centered", APP_DRAW_CAPTION_CENTERED},
    {"draw_caption_nothing", APP_DRAW_CAPTION_NOTHING},
    {"draw_caption_narrow", APP_DRAW_CAPTION_NARROW},
};

#define GUI_DRAW_CAPTION_CHECKS_LEN                                                                \
    (sizeof(gui_draw_caption_checks) / sizeof(gui_draw_caption_checks[0]))

static const StatusCheck gui_simple_static_checks[] = {
    {"gui_simple_static_empty", APP_GUI_SIMPLE_STATIC_EMPTY},
    {"gui_simple_static_labelled", APP_GUI_SIMPLE_STATIC_LABELLED},
};

#define GUI_SIMPLE_STATIC_CHECKS_LEN                                                               \
    (sizeof(gui_simple_static_checks) / sizeof(gui_simple_static_checks[0]))

static const StatusCheck gui_control_messages_checks[] = {
    {"gui_ctlmsg_format_query", APP_GUI_CTLMSG_FORMAT_QUERY},
    {"gui_ctlmsg_format_other", APP_GUI_CTLMSG_FORMAT_OTHER},
    {"gui_ctlmsg_style_in_create", APP_GUI_CTLMSG_STYLE_IN_CREATE},
    {"gui_ctlmsg_style_window", APP_GUI_CTLMSG_STYLE_WINDOW},
    {"gui_ctlmsg_style_rewritten", APP_GUI_CTLMSG_STYLE_REWRITTEN},
    {"gui_ctlmsg_other_longs", APP_GUI_CTLMSG_OTHER_LONGS},
    {"gui_ctlmsg_prop_atoms", APP_GUI_CTLMSG_PROP_ATOMS},
    {"gui_ctlmsg_prop_references", APP_GUI_CTLMSG_PROP_REFERENCES},
    {"gui_ctlmsg_nccreate_frame", APP_GUI_CTLMSG_NCCREATE_FRAME},
    {"gui_ctlmsg_create_move", APP_GUI_CTLMSG_CREATE_MOVE},
    {"gui_ctlmsg_destroy_hidden", APP_GUI_CTLMSG_DESTROY_HIDDEN},
    {"gui_ctlmsg_child_activate", APP_GUI_CTLMSG_CHILD_ACTIVATE},
    {"gui_ctlmsg_static_edge", APP_GUI_CTLMSG_STATIC_EDGE},
    {"gui_ctlmsg_corner_routed", APP_GUI_CTLMSG_CORNER_ROUTED},
    {"gui_ctlmsg_destroy_moves", APP_GUI_CTLMSG_DESTROY_MOVES},
    {"gui_ctlmsg_stack_balance", APP_GUI_CTLMSG_STACK_BALANCE},
};

#define GUI_CONTROL_MESSAGES_CHECKS_LEN                                                            \
    (sizeof(gui_control_messages_checks) / sizeof(gui_control_messages_checks[0]))

static const StatusCheck gui_clip_paint_checks[] = {
    {"gui_clip_moved", APP_GUI_CLIP_MOVED},
    {"gui_clip_grown", APP_GUI_CLIP_GROWN},
    {"gui_clip_shrunk", APP_GUI_CLIP_SHRUNK},
    {"gui_clip_never_painted", APP_GUI_CLIP_NEVER_PAINTED},
    {"gui_clip_uncovered", APP_GUI_CLIP_UNCOVERED},
    {"gui_clip_owed_under", APP_GUI_CLIP_OWED_UNDER},
    {"gui_clip_sibling", APP_GUI_CLIP_SIBLING},
    {"gui_clip_order", APP_GUI_CLIP_ORDER},
    {"gui_clip_shown", APP_GUI_CLIP_SHOWN},
    {"gui_clip_shown_inactive", APP_GUI_CLIP_SHOWN_INACTIVE},
    {"gui_clip_moved_kept", APP_GUI_CLIP_MOVED_KEPT},
    {"gui_clip_not_copied", APP_GUI_CLIP_NOT_COPIED},
    {"gui_clip_not_redrawn", APP_GUI_CLIP_NOT_REDRAWN},
    {"gui_clip_owed_again", APP_GUI_CLIP_OWED_AGAIN},
    {"gui_clip_hidden", APP_GUI_CLIP_HIDDEN},
    {"gui_clip_waits", APP_GUI_CLIP_WAITS},
};

#define GUI_CLIP_PAINT_CHECKS_LEN (sizeof(gui_clip_paint_checks) / sizeof(gui_clip_paint_checks[0]))

static const StatusCheck gui_clip_carry_checks[] = {
    {"gui_carry_children", APP_CLIP_CARRY_CHILDREN},
    {"gui_carry_owed", APP_CLIP_CARRY_OWED},
    {"gui_carry_taken", APP_CLIP_CARRY_TAKEN},
    {"gui_carry_kept_bits", APP_CLIP_CARRY_KEPT_BITS},
    {"gui_carry_across", APP_CLIP_CARRY_ACROSS},
    {"gui_carry_focus", APP_CLIP_CARRY_FOCUS},
};

#define GUI_CLIP_CARRY_CHECKS_LEN (sizeof(gui_clip_carry_checks) / sizeof(gui_clip_carry_checks[0]))

static const StatusCheck gui_menu_waits_checks[] = {
    {"gui_menu_waits_posted", APP_GUI_MENU_WAITS_POSTED},
    {"gui_menu_waits_drawn_under", APP_GUI_MENU_WAITS_DRAWN_UNDER},
    {"gui_menu_waits_mark_kept", APP_GUI_MENU_WAITS_MARK_KEPT},
    {"gui_menu_waits_second_press", APP_GUI_MENU_WAITS_SECOND_PRESS},
    {"gui_menu_waits_filtered", APP_GUI_MENU_WAITS_FILTERED},
    {"gui_menu_waits_mark_gone", APP_GUI_MENU_WAITS_MARK_GONE},
    {"gui_menu_waits_desktop", APP_GUI_MENU_WAITS_DESKTOP},
};

#define GUI_MENU_WAITS_CHECKS_LEN (sizeof(gui_menu_waits_checks) / sizeof(gui_menu_waits_checks[0]))

static const StatusCheck gui_menu_buttons_checks[] = {
    {"gui_menu_buttons_away", APP_GUI_MENU_BUTTONS_AWAY},
    {"gui_menu_buttons_dragged", APP_GUI_MENU_BUTTONS_DRAGGED},
    {"gui_menu_buttons_grayed", APP_GUI_MENU_BUTTONS_GRAYED},
    {"gui_menu_buttons_default", APP_GUI_MENU_BUTTONS_DEFAULT},
    {"gui_menu_buttons_popup", APP_GUI_MENU_BUTTONS_POPUP},
    {"gui_menu_buttons_icon_again", APP_GUI_MENU_BUTTONS_ICON_AGAIN},
    {"gui_menu_buttons_icon_twice", APP_GUI_MENU_BUTTONS_ICON_TWICE},
};

#define GUI_MENU_BUTTONS_CHECKS_LEN                                                                \
    (sizeof(gui_menu_buttons_checks) / sizeof(gui_menu_buttons_checks[0]))

static const StatusCheck gui_icon_menu_checks[] = {
    {"gui_icon_menu_words", APP_GUI_ICON_MENU_WORDS},
    {"gui_icon_menu_picture", APP_GUI_ICON_MENU_PICTURE},
    {"gui_icon_menu_place", APP_GUI_ICON_MENU_PLACE},
    {"gui_icon_menu_twice", APP_GUI_ICON_MENU_TWICE},
    {"gui_icon_menu_again", APP_GUI_ICON_MENU_AGAIN},
    {"gui_icon_menu_closed", APP_GUI_ICON_MENU_CLOSED},
};

#define GUI_ICON_MENU_CHECKS_LEN (sizeof(gui_icon_menu_checks) / sizeof(gui_icon_menu_checks[0]))

static const StatusCheck gui_mdi_checks[] = {
    {"mdi_made", APP_GUI_MDI_MADE},
    {"mdi_list", APP_GUI_MDI_LIST},
    {"mdi_keys", APP_GUI_MDI_KEYS},
    {"mdi_maximized", APP_GUI_MDI_MAXIMIZED},
    {"mdi_placed", APP_GUI_MDI_PLACED},
    {"mdi_bars", APP_GUI_MDI_BARS},
    {"mdi_more", APP_GUI_MDI_MORE},
    {"mdi_closed", APP_GUI_MDI_CLOSED},
    {"mdi_stack_balance", APP_GUI_MDI_STACK_BALANCE},
};

#define GUI_MDI_CHECKS_LEN (sizeof(gui_mdi_checks) / sizeof(gui_mdi_checks[0]))

static const StatusCheck gui_mdi_rules_checks[] = {
    {"mdi_rules_bars", APP_GUI_MDI_RULES_BARS},
    {"mdi_rules_scrolled", APP_GUI_MDI_RULES_SCROLLED},
    {"mdi_rules_icons", APP_GUI_MDI_RULES_ICONS},
    {"mdi_rules_listed", APP_GUI_MDI_RULES_LISTED},
    {"mdi_rules_bar", APP_GUI_MDI_RULES_BAR},
    {"mdi_rules_activated", APP_GUI_MDI_RULES_ACTIVATED},
    {"mdi_rules_turns", APP_GUI_MDI_RULES_TURNS},
    {"mdi_rules_last", APP_GUI_MDI_RULES_LAST},
    {"mdi_rules_made", APP_GUI_MDI_RULES_MADE},
    {"mdi_rules_maximized", APP_GUI_MDI_RULES_MAXIMIZED},
    {"mdi_rules_asked", APP_GUI_MDI_RULES_ASKED},
    {"mdi_rules_commands", APP_GUI_MDI_RULES_COMMANDS},
    {"mdi_rules_keys", APP_GUI_MDI_RULES_KEYS},
    {"mdi_rules_arranged", APP_GUI_MDI_RULES_ARRANGED},
    {"mdi_rules_raised", APP_GUI_MDI_RULES_RAISED},
    {"mdi_rules_stack_balance", APP_GUI_MDI_RULES_STACK_BALANCE},
};

#define GUI_MDI_RULES_CHECKS_LEN (sizeof(gui_mdi_rules_checks) / sizeof(gui_mdi_rules_checks[0]))

static const StatusCheck gui_box_indirect_checks[] = {
    {"gui_box_indirect_words", APP_GUI_BOX_INDIRECT_WORDS},
    {"gui_box_indirect_callback", APP_GUI_BOX_INDIRECT_CALLBACK},
    {"gui_box_indirect_owner", APP_GUI_BOX_INDIRECT_OWNER},
    {"gui_box_indirect_refused", APP_GUI_BOX_INDIRECT_REFUSED},
};

#define GUI_BOX_INDIRECT_CHECKS_LEN                                                                \
    (sizeof(gui_box_indirect_checks) / sizeof(gui_box_indirect_checks[0]))

static const StatusCheck gui_box_layout_checks[] = {
    {"gui_box_layout_plain", APP_GUI_BOX_LAYOUT_PLAIN},
    {"gui_box_layout_buttons", APP_GUI_BOX_LAYOUT_BUTTONS},
    {"gui_box_layout_icon", APP_GUI_BOX_LAYOUT_ICON},
    {"gui_box_layout_broken", APP_GUI_BOX_LAYOUT_BROKEN},
    {"gui_box_layout_caption", APP_GUI_BOX_LAYOUT_CAPTION},
};

#define GUI_BOX_LAYOUT_CHECKS_LEN (sizeof(gui_box_layout_checks) / sizeof(gui_box_layout_checks[0]))

static const StatusCheck gui_held_dc_checks[] = {
    {"gui_held_dc_before_shown", APP_GUI_HELD_DC_BEFORE_SHOWN},
    {"gui_held_dc_moved", APP_GUI_HELD_DC_MOVED},
    {"gui_held_dc_sized", APP_GUI_HELD_DC_SIZED},
    {"gui_held_dc_framed", APP_GUI_HELD_DC_FRAMED},
    {"gui_held_dc_parent_moved", APP_GUI_HELD_DC_PARENT_MOVED},
    {"gui_held_dc_given", APP_GUI_HELD_DC_GIVEN},
    {"gui_held_dc_paint_moved", APP_GUI_HELD_DC_PAINT_MOVED},
    {"gui_held_dc_left_out", APP_GUI_HELD_DC_LEFT_OUT},
};

#define GUI_HELD_DC_CHECKS_LEN (sizeof(gui_held_dc_checks) / sizeof(gui_held_dc_checks[0]))

static const StatusCheck gui_own_dc_checks[] = {
    {"gui_own_dc_kept", APP_GUI_OWN_DC_KEPT},         {"gui_own_dc_others", APP_GUI_OWN_DC_OTHERS},
    {"gui_own_dc_gone", APP_GUI_OWN_DC_GONE},         {"gui_own_dc_paints", APP_GUI_OWN_DC_PAINTS},
    {"gui_own_dc_restores", APP_GUI_OWN_DC_RESTORES}, {"gui_own_dc_scales", APP_GUI_OWN_DC_SCALES},
    {"gui_own_dc_shared", APP_GUI_OWN_DC_SHARED},     {"gui_own_dc_flags", APP_GUI_OWN_DC_FLAGS},
};

#define GUI_OWN_DC_CHECKS_LEN (sizeof(gui_own_dc_checks) / sizeof(gui_own_dc_checks[0]))

static const StatusCheck gui_given_dc_checks[] = {
    {"gui_given_dc_push", APP_GUI_GIVEN_DC_PUSH},
    {"gui_given_dc_check", APP_GUI_GIVEN_DC_CHECK},
    {"gui_given_dc_group", APP_GUI_GIVEN_DC_GROUP},
    {"gui_given_dc_static", APP_GUI_GIVEN_DC_STATIC},
    {"gui_given_dc_clipped", APP_GUI_GIVEN_DC_CLIPPED},
    {"gui_given_dc_wrapped", APP_GUI_GIVEN_DC_WRAPPED},
};

#define GUI_GIVEN_DC_CHECKS_LEN (sizeof(gui_given_dc_checks) / sizeof(gui_given_dc_checks[0]))

static const StatusCheck gui_empty_bar_checks[] = {
    {"gui_empty_bar_made", APP_GUI_EMPTY_BAR_MADE},
    {"gui_empty_bar_set", APP_GUI_EMPTY_BAR_SET},
    {"gui_empty_bar_waits", APP_GUI_EMPTY_BAR_WAITS},
    {"gui_empty_bar_filled", APP_GUI_EMPTY_BAR_FILLED},
    {"gui_empty_bar_emptied", APP_GUI_EMPTY_BAR_EMPTIED},
};

#define GUI_EMPTY_BAR_CHECKS_LEN (sizeof(gui_empty_bar_checks) / sizeof(gui_empty_bar_checks[0]))

static const StatusCheck gui_frame_styles_checks[] = {
    {"gui_frame_styles_popup", APP_GUI_FRAME_STYLES_POPUP},
    {"gui_frame_styles_given", APP_GUI_FRAME_STYLES_GIVEN},
    {"gui_frame_styles_child", APP_GUI_FRAME_STYLES_CHILD},
    {"gui_frame_styles_overlapped", APP_GUI_FRAME_STYLES_OVERLAPPED},
};

#define GUI_FRAME_STYLES_CHECKS_LEN                                                                \
    (sizeof(gui_frame_styles_checks) / sizeof(gui_frame_styles_checks[0]))

static const StatusCheck gui_many_classes_checks[] = {
    {"gui_many_classes_registered", APP_GUI_MANY_CLASSES_REGISTERED},
    {"gui_many_classes_found", APP_GUI_MANY_CLASSES_FOUND},
    {"gui_many_classes_windows", APP_GUI_MANY_CLASSES_WINDOWS},
    {"gui_many_classes_gone", APP_GUI_MANY_CLASSES_GONE},
    {"gui_many_classes_programs", APP_GUI_MANY_CLASSES_PROGRAMS},
    {"gui_many_classes_kept", APP_GUI_MANY_CLASSES_KEPT},
};

#define GUI_MANY_CLASSES_CHECKS_LEN                                                                \
    (sizeof(gui_many_classes_checks) / sizeof(gui_many_classes_checks[0]))

static const StatusCheck gui_box_answers_checks[] = {
    {"gui_box_answers_posted_ok_stays", APP_GUI_BOX_ANSWERS_POSTED_OK_STAYS},
    {"gui_box_answers_posted_ok", APP_GUI_BOX_ANSWERS_POSTED_OK},
    {"gui_box_answers_posted_cancel", APP_GUI_BOX_ANSWERS_POSTED_CANCEL},
    {"gui_box_answers_click", APP_GUI_BOX_ANSWERS_CLICK},
    {"gui_box_answers_space", APP_GUI_BOX_ANSWERS_SPACE},
    {"gui_box_answers_enter", APP_GUI_BOX_ANSWERS_ENTER},
    {"gui_box_answers_enter_unfocused", APP_GUI_BOX_ANSWERS_ENTER_UNFOCUSED},
    {"gui_box_answers_escape", APP_GUI_BOX_ANSWERS_ESCAPE},
    {"gui_box_answers_close", APP_GUI_BOX_ANSWERS_CLOSE},
    {"gui_box_answers_width", APP_GUI_BOX_ANSWERS_WIDTH},
};

#define GUI_BOX_ANSWERS_CHECKS_LEN                                                                 \
    (sizeof(gui_box_answers_checks) / sizeof(gui_box_answers_checks[0]))

static const StatusCheck gui_runtime_draw_checks[] = {
    {"gui_runtime_draw_pixel", APP_GUI_RUNTIME_DRAW_PIXEL},
    {"gui_runtime_draw_region", APP_GUI_RUNTIME_DRAW_REGION},
    {"gui_runtime_draw_path_order", APP_GUI_RUNTIME_DRAW_PATH_ORDER},
    {"gui_runtime_draw_path_figures", APP_GUI_RUNTIME_DRAW_PATH_FIGURES},
    {"gui_runtime_draw_path_left_out", APP_GUI_RUNTIME_DRAW_PATH_LEFT_OUT},
    {"gui_runtime_draw_path_grown", APP_GUI_RUNTIME_DRAW_PATH_GROWN},
    {"gui_runtime_draw_path_clip", APP_GUI_RUNTIME_DRAW_PATH_CLIP},
    {"gui_runtime_draw_path_kept", APP_GUI_RUNTIME_DRAW_PATH_KEPT},
    {"gui_runtime_draw_path_widened", APP_GUI_RUNTIME_DRAW_PATH_WIDENED},
    {"gui_runtime_draw_stack_balance", APP_GUI_RUNTIME_DRAW_STACK_BALANCE},
};

#define GUI_RUNTIME_DRAW_CHECKS_LEN                                                                \
    (sizeof(gui_runtime_draw_checks) / sizeof(gui_runtime_draw_checks[0]))

static const StatusCheck user_enum_props_checks[] = {
    {"user_enum_props_none", APP_USER_ENUM_PROPS_NONE},
    {"user_enum_props_each", APP_USER_ENUM_PROPS_EACH},
    {"user_enum_props_stop", APP_USER_ENUM_PROPS_STOP},
    {"user_enum_props_removed", APP_USER_ENUM_PROPS_REMOVED},
    {"user_enum_props_desktop", APP_USER_ENUM_PROPS_DESKTOP},
    {"user_enum_props_stack_balance", APP_USER_ENUM_PROPS_STACK_BALANCE},
};

#define USER_ENUM_PROPS_CHECKS_LEN                                                                 \
    (sizeof(user_enum_props_checks) / sizeof(user_enum_props_checks[0]))

static const StatusCheck user_runtime_calls_checks[] = {
    {"user_runtime_alpha", APP_USER_RUNTIME_ALPHA},
    {"user_runtime_ascii", APP_USER_RUNTIME_ASCII},
    {"user_runtime_table", APP_USER_RUNTIME_TABLE},
    {"user_runtime_class", APP_USER_RUNTIME_CLASS},
    {"user_runtime_stack_balance", APP_USER_RUNTIME_STACK_BALANCE},
};

#define USER_RUNTIME_CALLS_CHECKS_LEN                                                              \
    (sizeof(user_runtime_calls_checks) / sizeof(user_runtime_calls_checks[0]))

static const StatusCheck user_char_class_checks[] = {
    {"char_class_lower", APP_CHAR_CLASS_LOWER},
    {"char_class_alphanumeric", APP_CHAR_CLASS_ALPHANUMERIC},
    {"char_class_all", APP_CHAR_CLASS_ALL},
    {"char_class_low_byte", APP_CHAR_CLASS_LOW_BYTE},
    {"char_class_stack_balance", APP_CHAR_CLASS_STACK_BALANCE},
};

#define USER_CHAR_CLASS_CHECKS_LEN                                                                 \
    (sizeof(user_char_class_checks) / sizeof(user_char_class_checks[0]))

static const StatusCheck gui_fatal_box_checks[] = {
    {"gui_fatal_box", APP_GUI_FATAL_BOX},
    {"gui_fatal_closed", APP_GUI_FATAL_CLOSED},
    {"gui_fatal_quiet", APP_GUI_FATAL_QUIET},
    {"gui_fatal_not_asked", APP_GUI_FATAL_NOT_ASKED},
};

#define GUI_FATAL_BOX_CHECKS_LEN (sizeof(gui_fatal_box_checks) / sizeof(gui_fatal_box_checks[0]))

static const StatusCheck gui_box_face_checks[] = {
    {"gui_box_face_ended", APP_GUI_BOX_FACE_ENDED},
    {"gui_box_face_gap", APP_GUI_BOX_FACE_GAP},
    {"gui_box_face_right", APP_GUI_BOX_FACE_RIGHT},
    {"gui_box_face_left", APP_GUI_BOX_FACE_LEFT},
};

#define GUI_BOX_FACE_CHECKS_LEN (sizeof(gui_box_face_checks) / sizeof(gui_box_face_checks[0]))

static const StatusCheck gui_raise_across_checks[] = {
    {"gui_raise_active", APP_GUI_RAISE_ACTIVE},
    {"gui_raise_repainted", APP_GUI_RAISE_REPAINTED},
    {"gui_raise_ended", APP_GUI_RAISE_ENDED},
};

#define GUI_RAISE_ACROSS_CHECKS_LEN                                                                \
    (sizeof(gui_raise_across_checks) / sizeof(gui_raise_across_checks[0]))

static const StatusCheck gui_group_raise_checks[] = {
    {"gui_group_first", APP_GUI_GROUP_FIRST},
    {"gui_group_other_owner", APP_GUI_GROUP_OTHER_OWNER},
    {"gui_group_other_owned", APP_GUI_GROUP_OTHER_OWNED},
    {"gui_group_own_owner", APP_GUI_GROUP_OWN_OWNER},
    {"gui_group_own_owned", APP_GUI_GROUP_OWN_OWNED},
    {"gui_group_placed", APP_GUI_GROUP_PLACED},
    {"gui_group_moved", APP_GUI_GROUP_MOVED},
    {"gui_group_shown", APP_GUI_GROUP_SHOWN},
    {"gui_group_shown_placed", APP_GUI_GROUP_SHOWN_PLACED},
    {"gui_group_hidden", APP_GUI_GROUP_HIDDEN},
    {"gui_group_untouched", APP_GUI_GROUP_UNTOUCHED},
    {"gui_group_pressed", APP_GUI_GROUP_PRESSED},
    {"gui_group_pressed_otherwise", APP_GUI_GROUP_PRESSED_OTHERWISE},
    {"gui_group_pressed_deep", APP_GUI_GROUP_PRESSED_DEEP},
    {"gui_group_pressed_apart", APP_GUI_GROUP_PRESSED_APART},
    {"gui_group_pressed_below", APP_GUI_GROUP_PRESSED_BELOW},
};

#define GUI_GROUP_RAISE_CHECKS_LEN                                                                 \
    (sizeof(gui_group_raise_checks) / sizeof(gui_group_raise_checks[0]))

static const StatusCheck gui_busy_activation_checks[] = {
    {"gui_busy_first", APP_GUI_BUSY_FIRST},
    {"gui_busy_told", APP_GUI_BUSY_TOLD},
    {"gui_busy_active", APP_GUI_BUSY_ACTIVE},
    {"gui_busy_many_told", APP_GUI_BUSY_MANY_TOLD},
    {"gui_busy_many_active", APP_GUI_BUSY_MANY_ACTIVE},
    {"gui_busy_left", APP_GUI_BUSY_LEFT},
};

#define GUI_BUSY_ACTIVATION_CHECKS_LEN                                                             \
    (sizeof(gui_busy_activation_checks) / sizeof(gui_busy_activation_checks[0]))

static const StatusCheck gui_late_focus_checks[] = {
    {"gui_late_focus_window", APP_GUI_LATE_FOCUS_WINDOW},
    {"gui_late_focus_again", APP_GUI_LATE_FOCUS_AGAIN},
    {"gui_late_focus_dialog", APP_GUI_LATE_FOCUS_DIALOG},
    {"gui_late_focus_control", APP_GUI_LATE_FOCUS_CONTROL},
    {"gui_late_focus_asked", APP_GUI_LATE_FOCUS_ASKED},
    {"gui_late_focus_kept", APP_GUI_LATE_FOCUS_KEPT},
    {"gui_late_focus_once", APP_GUI_LATE_FOCUS_ONCE},
    {"gui_late_focus_toolbar", APP_GUI_LATE_FOCUS_TOOLBAR},
    {"gui_late_focus_gone", APP_GUI_LATE_FOCUS_GONE},
    {"gui_late_focus_destroyed", APP_GUI_LATE_FOCUS_DESTROYED},
    {"gui_late_focus_none", APP_GUI_LATE_FOCUS_NONE},
    {"gui_late_focus_thread", APP_GUI_LATE_FOCUS_THREAD},
    {"gui_late_focus_process", APP_GUI_LATE_FOCUS_PROCESS},
    {"gui_late_focus_front", APP_GUI_LATE_FOCUS_FRONT},
    {"gui_late_focus_shown", APP_GUI_LATE_FOCUS_SHOWN},
    {"gui_late_focus_own", APP_GUI_LATE_FOCUS_OWN},
};

#define GUI_LATE_FOCUS_CHECKS_LEN (sizeof(gui_late_focus_checks) / sizeof(gui_late_focus_checks[0]))

static const StatusCheck gui_bar_shown_checks[] = {
    {"gui_bar_first", APP_GUI_BAR_FIRST},
    {"gui_bar_shown", APP_GUI_BAR_SHOWN},
};

#define GUI_BAR_SHOWN_CHECKS_LEN (sizeof(gui_bar_shown_checks) / sizeof(gui_bar_shown_checks[0]))

static const StatusCheck gui_edit_hollow_checks[] = {
    {"gui_hollow_single", APP_GUI_HOLLOW_SINGLE},
    {"gui_hollow_multi", APP_GUI_HOLLOW_MULTI},
    {"gui_hollow_brush", APP_GUI_HOLLOW_BRUSH},
    {"gui_hollow_printed", APP_GUI_HOLLOW_PRINTED},
};

#define GUI_EDIT_HOLLOW_CHECKS_LEN                                                                 \
    (sizeof(gui_edit_hollow_checks) / sizeof(gui_edit_hollow_checks[0]))

static const StatusCheck gui_peek_input_checks[] = {
    {"gui_peek_press", APP_GUI_PEEK_PRESS},   {"gui_peek_taken", APP_GUI_PEEK_TAKEN},
    {"gui_peek_double", APP_GUI_PEEK_DOUBLE}, {"gui_peek_frame", APP_GUI_PEEK_FRAME},
    {"gui_peek_again", APP_GUI_PEEK_AGAIN},   {"gui_peek_disabled", APP_GUI_PEEK_DISABLED},
    {"gui_peek_key", APP_GUI_PEEK_KEY},       {"gui_peek_switch", APP_GUI_PEEK_SWITCH},
    {"gui_peek_filter", APP_GUI_PEEK_FILTER}, {"gui_peek_wait", APP_GUI_PEEK_WAIT},
};

#define GUI_PEEK_INPUT_CHECKS_LEN (sizeof(gui_peek_input_checks) / sizeof(gui_peek_input_checks[0]))

static const StatusCheck gui_wheel_checks[] = {
    {"gui_wheel_focus", APP_GUI_WHEEL_FOCUS},       {"gui_wheel_captured", APP_GUI_WHEEL_CAPTURED},
    {"gui_wheel_keys", APP_GUI_WHEEL_KEYS},         {"gui_wheel_joined", APP_GUI_WHEEL_JOINED},
    {"gui_wheel_parent", APP_GUI_WHEEL_PARENT},     {"gui_wheel_popup", APP_GUI_WHEEL_POPUP},
    {"gui_wheel_no_focus", APP_GUI_WHEEL_NO_FOCUS}, {"gui_wheel_menu", APP_GUI_WHEEL_MENU},
    {"gui_wheel_move", APP_GUI_WHEEL_MOVE},         {"gui_wheel_wait", APP_GUI_WHEEL_WAIT},
    {"gui_wheel_still", APP_GUI_WHEEL_STILL},       {"gui_wheel_call", APP_GUI_WHEEL_CALL},
    {"gui_wheel_present", APP_GUI_WHEEL_PRESENT},
};

#define GUI_WHEEL_CHECKS_LEN (sizeof(gui_wheel_checks) / sizeof(gui_wheel_checks[0]))

static const StatusCheck gui_wheel_lines_checks[] = {
    {"gui_wheel_lines_start", APP_GUI_WHEEL_LINES_START},
    {"gui_wheel_lines_set", APP_GUI_WHEEL_LINES_SET},
    {"gui_wheel_lines_kept", APP_GUI_WHEEL_LINES_KEPT},
    {"gui_wheel_lines_told", APP_GUI_WHEEL_LINES_TOLD},
};

#define GUI_WHEEL_LINES_CHECKS_LEN                                                                 \
    (sizeof(gui_wheel_lines_checks) / sizeof(gui_wheel_lines_checks[0]))

static const StatusCheck gui_wheel_controls_checks[] = {
    {"gui_wheel_controls_memo", APP_GUI_WHEEL_CONTROLS_MEMO},
    {"gui_wheel_controls_parts", APP_GUI_WHEEL_CONTROLS_PARTS},
    {"gui_wheel_controls_lines", APP_GUI_WHEEL_CONTROLS_LINES},
    {"gui_wheel_controls_shift", APP_GUI_WHEEL_CONTROLS_SHIFT},
    {"gui_wheel_controls_across", APP_GUI_WHEEL_CONTROLS_ACROSS},
    {"gui_wheel_controls_bare", APP_GUI_WHEEL_CONTROLS_BARE},
    {"gui_wheel_controls_single", APP_GUI_WHEEL_CONTROLS_SINGLE},
    {"gui_wheel_controls_list", APP_GUI_WHEEL_CONTROLS_LIST},
    {"gui_wheel_controls_list_bare", APP_GUI_WHEEL_CONTROLS_LIST_BARE},
    {"gui_wheel_controls_columns", APP_GUI_WHEEL_CONTROLS_COLUMNS},
    {"gui_wheel_controls_wide", APP_GUI_WHEEL_CONTROLS_WIDE},
    {"gui_wheel_controls_combo", APP_GUI_WHEEL_CONTROLS_COMBO},
    {"gui_wheel_controls_combo_edit", APP_GUI_WHEEL_CONTROLS_COMBO_EDIT},
    {"gui_wheel_controls_combo_list", APP_GUI_WHEEL_CONTROLS_COMBO_LIST},
    {"gui_wheel_controls_tree", APP_GUI_WHEEL_CONTROLS_TREE},
};

#define GUI_WHEEL_CONTROLS_CHECKS_LEN                                                              \
    (sizeof(gui_wheel_controls_checks) / sizeof(gui_wheel_controls_checks[0]))

static const StatusCheck gui_menu_timers_checks[] = {
    {"gui_menu_timers_inside", APP_GUI_MENU_TIMERS_INSIDE},
    {"gui_menu_timers_idle", APP_GUI_MENU_TIMERS_IDLE},
    {"gui_menu_timers_stack_balance", APP_GUI_MENU_TIMERS_STACK_BALANCE},
    {"gui_menu_timers_idle_paint", APP_GUI_MENU_TIMERS_IDLE_PAINT},
};

#define GUI_MENU_TIMERS_CHECKS_LEN                                                                 \
    (sizeof(gui_menu_timers_checks) / sizeof(gui_menu_timers_checks[0]))

static const StatusCheck gui_resize_children_checks[] = {
    {"resize_children_own", APP_GUI_RESIZE_CHILDREN_OWN},
    {"resize_children_other", APP_GUI_RESIZE_CHILDREN_OTHER},
};

#define GUI_RESIZE_CHILDREN_CHECKS_LEN                                                             \
    (sizeof(gui_resize_children_checks) / sizeof(gui_resize_children_checks[0]))

static const StatusCheck gui_mono_brush_checks[] = {
    {"mono_brush_levels", APP_GUI_MONO_BRUSH_LEVELS},
    {"mono_brush_fill_rect", APP_GUI_MONO_BRUSH_FILL_RECT},
    {"mono_brush_patblt", APP_GUI_MONO_BRUSH_PATBLT},
    {"mono_brush_shape", APP_GUI_MONO_BRUSH_SHAPE},
};

#define GUI_MONO_BRUSH_CHECKS_LEN (sizeof(gui_mono_brush_checks) / sizeof(gui_mono_brush_checks[0]))

static const StatusCheck gui_pages_checks[] = {
    {"pages_control", APP_GUI_PAGES_CONTROL},
    {"pages_face", APP_GUI_PAGES_FACE},
};

#define GUI_PAGES_CHECKS_LEN (sizeof(gui_pages_checks) / sizeof(gui_pages_checks[0]))

static const StatusCheck user_menuex_checks[] = {
    {"user_menuex_loads", APP_USER_MENUEX_LOADS},
    {"user_menuex_items", APP_USER_MENUEX_ITEMS},
    {"user_menuex_cut", APP_USER_MENUEX_CUT},
    {"user_menuex_by_command", APP_USER_MENUEX_BY_COMMAND},
    {"user_menuex_refused", APP_USER_MENUEX_REFUSED},
    {"user_menuex_help_ids", APP_USER_MENUEX_HELP_IDS},
    {"user_menuex_insert", APP_USER_MENUEX_INSERT},
    {"user_menuex_set", APP_USER_MENUEX_SET},
    {"user_menuex_default", APP_USER_MENUEX_DEFAULT},
    {"user_menuex_radio", APP_USER_MENUEX_RADIO},
    {"user_menuex_marks", APP_USER_MENUEX_MARKS},
};

#define USER_MENUEX_CHECKS_LEN (sizeof(user_menuex_checks) / sizeof(user_menuex_checks[0]))

static const StatusCheck user_menu_levels_checks[] = {
    {"user_menu_levels_system", APP_USER_MENU_LEVELS_SYSTEM},
    {"user_menu_levels_bar", APP_USER_MENU_LEVELS_BAR},
    {"user_menu_levels_back", APP_USER_MENU_LEVELS_BACK},
    {"user_menu_levels_alone", APP_USER_MENU_LEVELS_ALONE},
    {"user_menu_levels_gone", APP_USER_MENU_LEVELS_GONE},
    {"user_menu_levels_rects", APP_USER_MENU_LEVELS_RECTS},
};

#define USER_MENU_LEVELS_CHECKS_LEN                                                                \
    (sizeof(user_menu_levels_checks) / sizeof(user_menu_levels_checks[0]))

static const StatusCheck user_menu_cascade_checks[] = {
    {"user_menu_cascade_keys_open", APP_USER_MENU_CASCADE_KEYS_OPEN},
    {"user_menu_cascade_keys_back", APP_USER_MENU_CASCADE_KEYS_BACK},
    {"user_menu_cascade_keys_choose", APP_USER_MENU_CASCADE_KEYS_CHOOSE},
    {"user_menu_cascade_mouse_open", APP_USER_MENU_CASCADE_MOUSE_OPEN},
    {"user_menu_cascade_mouse_choose", APP_USER_MENU_CASCADE_MOUSE_CHOOSE},
    {"user_menu_cascade_hover", APP_USER_MENU_CASCADE_HOVER},
    {"user_menu_cascade_params", APP_USER_MENU_CASCADE_PARAMS},
    {"user_menu_cascade_keyed_hover", APP_USER_MENU_CASCADE_KEYED_HOVER},
};

#define USER_MENU_CASCADE_CHECKS_LEN                                                               \
    (sizeof(user_menu_cascade_checks) / sizeof(user_menu_cascade_checks[0]))

static const StatusCheck user_menu_crossing_checks[] = {
    {"user_menu_crossing_rest", APP_USER_MENU_CROSSING_REST},
    {"user_menu_crossing_enter", APP_USER_MENU_CROSSING_ENTER},
    {"user_menu_crossing_back", APP_USER_MENU_CROSSING_BACK},
    {"user_menu_crossing_key", APP_USER_MENU_CROSSING_KEY},
    {"user_menu_crossing_press", APP_USER_MENU_CROSSING_PRESS},
    {"user_menu_crossing_click", APP_USER_MENU_CROSSING_CLICK},
    {"user_menu_crossing_edge", APP_USER_MENU_CROSSING_EDGE},
};

#define USER_MENU_CROSSING_CHECKS_LEN                                                              \
    (sizeof(user_menu_crossing_checks) / sizeof(user_menu_crossing_checks[0]))

static const StatusCheck user_menu_paint_checks[] = {
    {"user_menu_paint_waiting", APP_USER_MENU_PAINT_WAITING},
    {"user_menu_paint_edge", APP_USER_MENU_PAINT_EDGE},
    {"user_menu_paint_uncovered", APP_USER_MENU_PAINT_UNCOVERED},
    {"user_menu_paint_other_thread", APP_USER_MENU_PAINT_OTHER_THREAD},
    {"user_menu_paint_beside", APP_USER_MENU_PAINT_BESIDE},
};

#define USER_MENU_PAINT_CHECKS_LEN                                                                 \
    (sizeof(user_menu_paint_checks) / sizeof(user_menu_paint_checks[0]))

static const StatusCheck user_menu_sends_checks[] = {
    {"user_menu_sends_menu", APP_USER_MENU_SENDS_MENU},
    {"user_menu_sends_move", APP_USER_MENU_SENDS_MOVE},
};

#define USER_MENU_SENDS_CHECKS_LEN                                                                 \
    (sizeof(user_menu_sends_checks) / sizeof(user_menu_sends_checks[0]))

static void run_gui_status_checks(const SuiteContext *context, const StatusCheck *checks,
                                  size_t checks_len)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *process = run_status_program(context, checks, checks_len);
    const SchedulerStats *stats = scheduler_stats();

    /* How often GetMessageA waited, and was woken or timed out: it has to have. */
    serial_write("DEBUG: blocks=");
    serial_write_dec(stats->blocks);
    serial_write(" wakes=");
    serial_write_dec(stats->wakes);
    serial_write(" timeouts=");
    serial_write_dec(stats->timeouts);
    serial_putc('\n');

    if (process != NULL) {
        check_reaped(context, &process, 1, baseline);
    }

    qemu_test_check("gui_released", gui_nothing_live());
}

/*
 * The DIB section program's fixed run, and what reading the section in and
 * writing it back cost: a call reads in only the rows on pages the program
 * wrote since, and one that draws a few pixels writes back the rows it drew,
 * not the whole picture (ADR-253). Before, the run read about 20,000 rows
 * and wrote back about 5,300.
 */
static void run_gui_section_cost(const SuiteContext *context)
{
    user32_section_stats_reset();
    run_gui_status_checks(context, gui_section_cost_checks, GUI_SECTION_COST_CHECKS_LEN);

    const User32SectionStats *stats = user32_section_stats();

    serial_write("DEBUG: section reads=");
    serial_write_dec(stats->reads);
    serial_write(" rows_read=");
    serial_write_dec(stats->rows_read);
    serial_write(" rows_written=");
    serial_write_dec(stats->rows_written);
    serial_putc('\n');
    qemu_test_check("gui_section_writes_drawn",
                    stats->rows_written != 0 && stats->rows_written <= 1000U);
    qemu_test_check("gui_section_reads_written",
                    stats->reads != 0 && stats->rows_read != 0 && stats->rows_read <= 100U);
}

/*
 * The uncover program's frame once b is hidden and a has the foreground back:
 * the first settled desktop with one window up after there were two. a's
 * frame was redrawn active before it was told so, and must show it.
 */
static bool uncover_seen_both;
static bool uncover_captured;

static bool capture_uncover_frame(void)
{
    const GfxSurface *surface = display_desktop();
    uint32_t visible = user32_visible_windows();

    if (visible == 2) {
        uncover_seen_both = true;
    }
    if (surface == NULL || visible != 1 || !uncover_seen_both) {
        return false;
    }

    uncover_captured = true;
    gfx_suites_report_frame("uncover", surface);

    return true;
}

static void run_gui_uncover_checks(const SuiteContext *context)
{
    uncover_seen_both = false;
    uncover_captured = false;
    user32_on_settled(capture_uncover_frame);
    run_gui_status_checks(context, gui_uncover_checks, GUI_UNCOVER_CHECKS_LEN);
    user32_on_settled(NULL);
    qemu_test_check("frame_captured", uncover_captured);
}

/*
 * Scene B: what the program drew, once the desktop has settled (ADR-074).
 * A G program's frame is the same, drawn with pens and brushes (ADR-092).
 */
#define GUI_FRAME_SCENE "mvp1"
#define GUI_GDI_SCENE "gdi"
#define GUI_DIALOG_SCENE "dialog"
#define GUI_SCROLLBAR_SCENE "scrollbar"
#define GUI_COMBO_SCENE "combo"
#define GUI_OWNER_DRAW_SCENE "owner_draw"
#define GUI_TOOL_WINDOW_SCENE "tool_window"
#define GUI_ABOUT_BOX_SCENE "about_box"
#define GUI_BROWSE_BOX_SCENE "browse_box"
#define GUI_MDI_FRAME_SCENE "mdi_frame"

static const char *frame_scene;
static bool frame_captured;
static bool frame_held;

static bool capture_frame(void)
{
    const GfxSurface *surface = display_desktop();

    if (surface == NULL) {
        return true;
    }

    frame_captured = true;
    if (display_shown() != 0) {
        gfx_suites_report_shown(frame_scene);
    } else {
        gfx_suites_report_frame(frame_scene, surface);
    }

    if (frame_held) {
        gfx_suites_wait_for_capture(frame_scene);
    }

    return true;
}

/* DRAW13's mark, the last thing its picture gets before it is taken: where, and its colour. */
#define DOS_VIEW_MARK_X 400U
#define DOS_VIEW_MARK_Y 280U
#define DOS_VIEW_MARK_COLOUR 0x0000AAAAU
#define DOS_VIEW_LARGE_WIDTH 640U
#define DOS_VIEW_LARGE_HEIGHT 480U
#define DOS_VIEW_LARGE_FRAME 0x00FFFFFFU
/* The same mark in the window, scrolled to the picture's end, beside the arrow that made it. */
#define DOS_WINDOW_WIDTH 800U
#define DOS_WINDOW_MARK_X 337U
#define DOS_WINDOW_MARK_Y 238U
/* The desktop past the window of a picture with none in it, and the white it has instead. */
#define DOS_WORDS_WIDTH 640U
#define DOS_WORDS_DESKTOP_AT 479U
#define DOS_WORDS_DESKTOP 0x00008080U
#define DOS_WORDS_PANE_X 6U
#define DOS_WORDS_PANE_Y 53U
#define DOS_WORDS_PANE 0x00FFFFFFU

static bool capture_dos_view(void)
{
    const GfxSurface *desktop = display_desktop();

    /* Another program's thread comes here while the first waits for the display's server. */
    if (frame_captured) {
        return true;
    }
    if (desktop == NULL || desktop->width != 640U ||
        gfx_surface_row(desktop, DOS_VIEW_MARK_Y)[DOS_VIEW_MARK_X] != DOS_VIEW_MARK_COLOUR) {
        return false;
    }

    return capture_frame();
}

/*
 * Whether the frame round a DOS program's picture of the whole screen is there,
 * in every row: the last thing that is drawn. The program that shows the picture
 * takes it a row after another, and may be interrupted in the middle, so that
 * the last row is there while those above it are from before.
 */
static bool has_dos_view_frame(const GfxSurface *desktop)
{
    if (desktop == NULL || desktop->width != DOS_VIEW_LARGE_WIDTH) {
        return false;
    }
    for (uint32_t y = 0; y < DOS_VIEW_LARGE_HEIGHT; y++) {
        const uint32_t *row = gfx_surface_row(desktop, y);

        if (row[0] != DOS_VIEW_LARGE_FRAME ||
            row[DOS_VIEW_LARGE_WIDTH - 1U] != DOS_VIEW_LARGE_FRAME) {
            return false;
        }
    }

    return true;
}

/*
 * ADR-360: a DOS program's picture with the whole screen, driven by the
 * program that started it, and pinned with the mark the mouse made in it.
 */
static bool capture_dos_view_large(void)
{
    if (frame_captured) {
        return true;
    }

    return has_dos_view_frame(display_desktop()) && capture_frame();
}

static void run_dos_view_large_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_view_800x600", APP_DOS_VIEW_LARGE_600},
        {"dos_view_1024x768", APP_DOS_VIEW_LARGE_768},
        {"dos_view_both_ways", APP_DOS_VIEW_LARGE_BOTH},
        {"dos_view_last_text", APP_DOS_VIEW_LARGE_TEXT},
        {"dos_view_large_stack_balance", APP_DOS_VIEW_LARGE_STACK_BALANCE},
    };

    frame_scene = "dos_view_large";
    frame_captured = false;
    frame_held = true;
    user32_on_settled(capture_dos_view_large);
    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
    user32_on_settled(NULL);
    qemu_test_check("frame_captured", frame_captured);
    check_view_ended();
}

/* The picture that PLANES.EXE makes a mode for, its frame over all of the screen too. */
static void run_dos_view_planes_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_view_320x200", APP_DOS_VIEW_PLANES_200},
        {"dos_view_640x480", APP_DOS_VIEW_PLANES_480},
        {"dos_view_cga", APP_DOS_VIEW_PLANES_CGA},
        {"dos_view_own_mode", APP_DOS_VIEW_PLANES_OWN},
        {"dos_view_last_text", APP_DOS_VIEW_PLANES_TEXT},
        {"dos_view_planes_stack_balance", APP_DOS_VIEW_PLANES_STACK_BALANCE},
    };

    frame_scene = "dos_view_planes";
    frame_captured = false;
    frame_held = true;
    user32_on_settled(capture_dos_view_large);
    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
    user32_on_settled(NULL);
    qemu_test_check("frame_captured", frame_captured);
    check_view_ended();
}

static void run_dos_letters_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_letters_drawn", APP_DOS_LETTERS_DRAWN},
        {"dos_letters_last_text", APP_DOS_LETTERS_TEXT},
        {"dos_letters_stack_balance", APP_DOS_LETTERS_STACK_BALANCE},
    };

    frame_scene = "dos_letters";
    frame_captured = false;
    frame_held = true;
    user32_on_settled(capture_dos_view_large);
    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
    user32_on_settled(NULL);
    qemu_test_check("frame_captured", frame_captured);
    check_view_ended();
}

static bool capture_dos_window(void)
{
    const GfxSurface *desktop = display_desktop();

    if (frame_captured) {
        return true;
    }
    if (desktop == NULL || desktop->width != DOS_WINDOW_WIDTH ||
        gfx_surface_row(desktop, DOS_WINDOW_MARK_Y)[DOS_WINDOW_MARK_X] != DOS_VIEW_MARK_COLOUR) {
        return false;
    }

    return capture_frame();
}

static bool capture_dos_window_words(void)
{
    const GfxSurface *desktop = display_desktop();

    if (frame_captured) {
        return true;
    }
    if (desktop == NULL || desktop->width != DOS_WORDS_WIDTH ||
        gfx_surface_row(desktop, DOS_WORDS_DESKTOP_AT)[DOS_WORDS_WIDTH - 1U] != DOS_WORDS_DESKTOP ||
        gfx_surface_row(desktop, DOS_WORDS_PANE_Y)[DOS_WORDS_PANE_X] != DOS_WORDS_PANE) {
        return false;
    }

    return capture_frame();
}

/*
 * ADR-362: the picture in a window, pinned as DRAW13's is after the mouse was
 * placed in it, scrolled to its last corner.
 */
static void run_dos_window_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_window_framed", APP_DOS_WINDOW_FRAMED},
        {"dos_window_scrolled", APP_DOS_WINDOW_SCROLLED},
        {"dos_window_mouse", APP_DOS_WINDOW_MOUSE},
        {"dos_window_whole", APP_DOS_WINDOW_WHOLE},
        {"dos_window_asked", APP_DOS_WINDOW_ASKED},
        {"dos_window_fits", APP_DOS_WINDOW_FITS},
        {"dos_window_text", APP_DOS_WINDOW_TEXT},
        {"dos_window_finished", APP_DOS_WINDOW_FINISHED},
        {"dos_window_said", APP_DOS_WINDOW_SAID},
        {"dos_window_closed", APP_DOS_WINDOW_CLOSED},
        {"dos_window_stack_balance", APP_DOS_WINDOW_STACK_BALANCE},
    };

    frame_scene = "dos_window";
    frame_captured = false;
    frame_held = true;
    user32_on_settled(capture_dos_window);
    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
    user32_on_settled(NULL);
    qemu_test_check("frame_captured", frame_captured);
    check_view_ended();
}

static void run_dos_window_words_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_window_words_shown", APP_DOS_WINDOW_WORDS_SHOWN},
        {"dos_window_words_whole", APP_DOS_WINDOW_WORDS_WHOLE},
        {"dos_window_words_text", APP_DOS_WINDOW_WORDS_TEXT},
        {"dos_window_words_stack_balance", APP_DOS_WINDOW_WORDS_STACK_BALANCE},
    };

    frame_scene = "dos_window_words";
    frame_captured = false;
    frame_held = true;
    user32_on_settled(capture_dos_window_words);
    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
    user32_on_settled(NULL);
    qemu_test_check("frame_captured", frame_captured);
    check_view_ended();
}

static void run_dos_view_suite(const SuiteContext *context)
{
    static const AppCheck checks[] = {
        {"dos_view_shown", APP_DOS_VIEW_SHOWN},
        {"dos_view_drawn", APP_DOS_VIEW_DRAWN},
        {"dos_view_console", APP_DOS_VIEW_CONSOLE},
        {"dos_view_colours", APP_DOS_VIEW_COLOURS},
        {"dos_view_moved", APP_DOS_VIEW_MOVED},
        {"dos_view_mouse", APP_DOS_VIEW_MOUSE},
        {"dos_view_away", APP_DOS_VIEW_AWAY},
        {"dos_view_text", APP_DOS_VIEW_TEXT},
        {"dos_view_ended", APP_DOS_VIEW_ENDED},
        {"dos_view_stack_balance", APP_DOS_VIEW_STACK_BALANCE},
    };

    frame_scene = "dos_view";
    frame_captured = false;
    frame_held = true;
    user32_on_settled(capture_dos_view);
    run_self_checking_application(context, checks, sizeof(checks) / sizeof(checks[0]));
    user32_on_settled(NULL);
    qemu_test_check("frame_captured", frame_captured);
    check_view_ended();
}

/*
 * The program runs as any W95T program does; its frame is hashed the first
 * time it waits for a message with everything painted, and, for the
 * screendump, held until the host has it.
 */
static void run_gui_frame_checks(const SuiteContext *context, const char *scene, bool held)
{
    PhysRange stack;

    if (!start_program(context, &stack)) {
        qemu_test_check("process_exited", false);
        return;
    }

    frame_scene = scene;
    frame_captured = false;
    frame_held = held;
    user32_on_settled(capture_frame);
    qemu_test_check("process_exited", run_program(stack));
    user32_on_settled(NULL);

    qemu_test_check("frame_captured", frame_captured);
    qemu_test_check("boot_objects_intact", boot_objects_intact(context->catalog));
}

/* The desktop at its own mode again: 640x480, reported in 32 bits. */
static bool desktop_back(void)
{
    const GfxSurface *desktop = display_desktop();

    return desktop != NULL && desktop->width == 640U && desktop->height == 480U &&
           display_reported_bits() == 32U;
}

/*
 * ADR-415: a program that ends with its exclusive mode set: the desktop's mode
 * back at its end, and nothing of the bigger screen kept.
 */
static void run_exclusive_end_checks(const SuiteContext *context)
{
    static const AppCheck end_checks[] = {
        {"excl_end_set", APP_EXCLEND_SET},
    };

    run_self_checking_application(context, end_checks, sizeof(end_checks) / sizeof(end_checks[0]));
    qemu_test_check("excl_end_desktop", desktop_back());
}

/*
 * ADR-415: a program that faults with its exclusive mode set, started by another
 * that waits for it: the mode back at the waiter's next call, and the screen
 * the faulting program's alone while it holds it. The faulting thread ends in
 * no call of its own, where telling its windows would call into it outside
 * the gate (the kernel's panic once).
 */
static void run_exclusive_crash_checks(const SuiteContext *context)
{
    static const AppCheck crash_checks[] = {
        {"excl_crash_back", APP_EXCLEND_CRASH_BACK},
        {"excl_crash_foreign", APP_EXCLEND_FOREIGN},
        {"excl_crash_not_owner", APP_EXCLEND_NOT_OWNER},
    };

    run_self_checking_application(context, crash_checks,
                                  sizeof(crash_checks) / sizeof(crash_checks[0]));
    qemu_test_check("excl_crash_desktop", desktop_back());
}

/*
 * ADR-415: an exclusive program's 16-bit buffer on the screen, held by the
 * screendump as the kernel says the screen shows it, its first wait for a
 * message being its frame; then the program's own checks.
 */
static void run_exclusive_screen_checks(const SuiteContext *context)
{
    static const AppCheck exclusive_checks[] = {
        {"excl_taken", APP_EXCL_TAKEN},       {"excl_mode", APP_EXCL_MODE},
        {"excl_buffers", APP_EXCL_BUFFERS},   {"excl_shown", APP_EXCL_SHOWN},
        {"excl_flip", APP_EXCL_FLIP},         {"excl_lost", APP_EXCL_LOST},
        {"excl_restored", APP_EXCL_RESTORED}, {"excl_desktop", APP_EXCL_DESKTOP},
        {"excl_memory", APP_EXCL_MEMORY},
    };

    frame_scene = "exclusive";
    frame_captured = false;
    frame_held = true;
    user32_on_settled(capture_frame);
    run_self_checking_application(context, exclusive_checks,
                                  sizeof(exclusive_checks) / sizeof(exclusive_checks[0]));
    user32_on_settled(NULL);
    qemu_test_check("frame_captured", frame_captured);
}

/*
 * A 256-colour exclusive screen, held at the program's first wait: its bytes
 * in the colours it gave them, and, recoloured, in the ones it gave after them
 * with nothing drawn between; or with a child window painted over them.
 */
static void run_exclusive_index_checks(const SuiteContext *context, const char *scene)
{
    static const AppCheck index_checks[] = {
        {"excl_index_refused", APP_EXCLIDX_REFUSED}, {"excl_index_mode", APP_EXCLIDX_MODE},
        {"excl_index_buffers", APP_EXCLIDX_BUFFERS}, {"excl_index_shown", APP_EXCLIDX_SHOWN},
        {"excl_index_back", APP_EXCLIDX_BACK},       {"excl_index_caps", APP_EXCLIDX_CAPS},
        {"excl_index_asked", APP_EXCLIDX_ASKED},     {"excl_index_child", APP_EXCLIDX_CHILD},
    };
    size_t count = sizeof(index_checks) / sizeof(index_checks[0]);

    frame_scene = scene;
    frame_captured = false;
    frame_held = true;
    user32_on_settled(capture_frame);
    /* The last is the child's, or the owned window's, which the other scenes do not make. */
    bool draws = strcmp(scene, "exclusive_child") == 0 || strcmp(scene, "exclusive_own") == 0;

    run_self_checking_application(context, index_checks, draws ? count : count - 1U);
    user32_on_settled(NULL);
    qemu_test_check("frame_captured", frame_captured);
}

/*
 * ADR-417: the same program with a box of its own over its screen, held as it
 * waits: the box drawn over the buffer, as Windows 95's GDI draws it on the
 * screen, and the screen still the program's after it.
 */
static void run_exclusive_box_checks(const SuiteContext *context)
{
    static const AppCheck box_checks[] = {
        {"excl_taken", APP_EXCL_TAKEN},       {"excl_mode", APP_EXCL_MODE},
        {"excl_buffers", APP_EXCL_BUFFERS},   {"excl_shown", APP_EXCL_SHOWN},
        {"excl_box_kept", APP_EXCL_BOX_KEPT},
    };

    frame_scene = "exclusive_box";
    frame_captured = false;
    frame_held = true;
    user32_on_settled(capture_frame);
    run_self_checking_application(context, box_checks, sizeof(box_checks) / sizeof(box_checks[0]));
    user32_on_settled(NULL);
    qemu_test_check("frame_captured", frame_captured);
}

/*
 * ADR-417: windows of the program's own above its screen, one under the
 * pointer, one closed, one never shown, and a stripe presented alone after
 * them: held at the program's first wait.
 */
static void run_exclusive_windows_checks(const SuiteContext *context)
{
    static const AppCheck windows_checks[] = {
        {"excl_taken", APP_EXCL_TAKEN},
        {"excl_mode", APP_EXCL_MODE},
        {"excl_buffers", APP_EXCL_BUFFERS},
        {"excl_shown", APP_EXCL_SHOWN},
        {"excl_windows_kept", APP_EXCL_WINDOWS_KEPT},
    };

    frame_scene = "exclusive_windows";
    frame_captured = false;
    frame_held = true;
    user32_on_settled(capture_frame);
    run_self_checking_application(context, windows_checks,
                                  sizeof(windows_checks) / sizeof(windows_checks[0]));
    user32_on_settled(NULL);
    qemu_test_check("frame_captured", frame_captured);
}

/*
 * A display call made inside a mode change's own send, from the program's
 * window procedure: the change goes on calling into the program after it.
 */
static void run_exclusive_nested_checks(const SuiteContext *context)
{
    static const AppCheck nested_checks[] = {
        {"excl_taken", APP_EXCL_TAKEN},
        {"excl_mode", APP_EXCL_MODE},
        {"excl_nested", APP_EXCL_NESTED},
    };

    run_self_checking_application(context, nested_checks,
                                  sizeof(nested_checks) / sizeof(nested_checks[0]));
}

/* Whether a box was over the buffer at a settle before this one. */
static bool box_was_over;

/* The first settle after the box has gone from over the buffer. */
static bool capture_box_gone(void)
{
    if (display_overlay_count() != 0) {
        box_was_over = true;
        return false;
    }
    if (!box_was_over) {
        return false;
    }

    return capture_frame();
}

/*
 * ADR-417: the same box closed, and a present after it: the buffer shows where
 * the box was, held at the program's wait after the box has gone.
 */
static void run_exclusive_box_gone_checks(const SuiteContext *context)
{
    static const AppCheck box_checks[] = {
        {"excl_taken", APP_EXCL_TAKEN},       {"excl_mode", APP_EXCL_MODE},
        {"excl_buffers", APP_EXCL_BUFFERS},   {"excl_shown", APP_EXCL_SHOWN},
        {"excl_box_kept", APP_EXCL_BOX_KEPT},
    };

    frame_scene = "exclusive_box_gone";
    frame_captured = false;
    frame_held = true;
    box_was_over = false;
    user32_on_settled(capture_box_gone);
    run_self_checking_application(context, box_checks, sizeof(box_checks) / sizeof(box_checks[0]));
    user32_on_settled(NULL);
    qemu_test_check("frame_captured", frame_captured);
}

/*
 * ddraw.flip (ADR-488): a flip chain on the screen through DDRAW.DLL, its
 * first wait for a message being its frame, then its own checks.
 */
static void run_ddraw_flip_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_flip_checks[] = {
        {"ddraw_flip_made", APP_DDRAW_FLIP_MADE},
        {"ddraw_flip_drawn", APP_DDRAW_FLIP_DRAWN},
        {"ddraw_flip_moved", APP_DDRAW_FLIP_MOVED},
        {"ddraw_flip_target", APP_DDRAW_FLIP_TARGET},
        {"ddraw_flip_refused", APP_DDRAW_FLIP_REFUSED},
        {"ddraw_flip_still_drawing", APP_DDRAW_FLIP_STILL_DRAWING},
        {"ddraw_flip_lost", APP_DDRAW_FLIP_LOST},
        {"ddraw_flip_ended", APP_DDRAW_FLIP_ENDED},
        {"ddraw_flip_stack_balance", APP_DDRAW_FLIP_STACK_BALANCE},
    };

    frame_scene = "flip";
    frame_captured = false;
    frame_held = true;
    user32_on_settled(capture_frame);
    run_self_checking_application(context, ddraw_flip_checks,
                                  sizeof(ddraw_flip_checks) / sizeof(ddraw_flip_checks[0]));
    user32_on_settled(NULL);
    qemu_test_check("frame_captured", frame_captured);
}

/*
 * ddraw.palette: a 256-colour chain's frame after a flip and a change of its
 * front's palette, as the screen shows it, and the palettes' rules.
 */
static void run_ddraw_palette_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_palette_checks[] = {
        {"ddraw_palette_flags", APP_DDRAW_PALETTE_FLAGS},
        {"ddraw_palette_refused", APP_DDRAW_PALETTE_REFUSED},
        {"ddraw_palette_words", APP_DDRAW_PALETTE_WORDS},
        {"ddraw_palette_made", APP_DDRAW_PALETTE_MADE},
        {"ddraw_palette_held", APP_DDRAW_PALETTE_HELD},
        {"ddraw_palette_ranges", APP_DDRAW_PALETTE_RANGES},
        {"ddraw_palette_shown", APP_DDRAW_PALETTE_SHOWN},
        {"ddraw_palette_ended", APP_DDRAW_PALETTE_ENDED},
        {"ddraw_palette_stack_balance", APP_DDRAW_PALETTE_STACK_BALANCE},
    };

    frame_scene = "palette";
    frame_captured = false;
    frame_held = true;
    user32_on_settled(capture_frame);
    run_self_checking_application(context, ddraw_palette_checks,
                                  sizeof(ddraw_palette_checks) / sizeof(ddraw_palette_checks[0]));
    user32_on_settled(NULL);
    qemu_test_check("frame_captured", frame_captured);
}

/* Whether the program's own picture is what the screen shows at its second wait. */
static bool primary_shown_again;

static bool capture_primary(void)
{
    if (!frame_captured) {
        (void) capture_frame();
        return false;
    }
    primary_shown_again = display_shown() != 0;

    return true;
}

/*
 * ddraw.primary: what a program drew on a 256-colour primary with no back
 * buffer, on the screen with no call that shows it, and there again once it is
 * drawn on after it was lost and restored.
 */
static void run_ddraw_primary_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_primary_checks[] = {
        {"ddraw_primary_made", APP_DDRAW_PRIMARY_MADE},
        {"ddraw_primary_refused", APP_DDRAW_PRIMARY_REFUSED},
        {"ddraw_primary_kept_pointer", APP_DDRAW_PRIMARY_KEPT_POINTER},
        {"ddraw_primary_drawn", APP_DDRAW_PRIMARY_DRAWN},
        {"ddraw_primary_lost", APP_DDRAW_PRIMARY_LOST},
        {"ddraw_primary_ended", APP_DDRAW_PRIMARY_ENDED},
        {"ddraw_primary_stack_balance", APP_DDRAW_PRIMARY_STACK_BALANCE},
    };

    frame_scene = "primary";
    frame_captured = false;
    frame_held = true;
    primary_shown_again = false;
    user32_on_settled(capture_primary);
    run_self_checking_application(context, ddraw_primary_checks,
                                  sizeof(ddraw_primary_checks) / sizeof(ddraw_primary_checks[0]));
    user32_on_settled(NULL);
    qemu_test_check("frame_captured", frame_captured);
    qemu_test_check("primary_shown_again", primary_shown_again);
}

/* ddraw.clipper: where a clipper lets blits draw, by a window and by a list. */
static void run_ddraw_clipper_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_clipper_checks[] = {
        {"ddraw_clipper_made", APP_DDRAW_CLIPPER_MADE},
        {"ddraw_clipper_window", APP_DDRAW_CLIPPER_WINDOW},
        {"ddraw_clipper_covered", APP_DDRAW_CLIPPER_COVERED},
        {"ddraw_clipper_copied", APP_DDRAW_CLIPPER_COPIED},
        {"ddraw_clipper_listed", APP_DDRAW_CLIPPER_LISTED},
        {"ddraw_clipper_refused", APP_DDRAW_CLIPPER_REFUSED},
        {"ddraw_clipper_ended", APP_DDRAW_CLIPPER_ENDED},
        {"ddraw_clipper_stack_balance", APP_DDRAW_CLIPPER_STACK_BALANCE},
    };

    run_self_checking_application(context, ddraw_clipper_checks,
                                  sizeof(ddraw_clipper_checks) / sizeof(ddraw_clipper_checks[0]));
}

/* ddraw.dc: what GDI leaves in a surface's memory through the DC it hands out. */
static void run_ddraw_dc_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_dc_checks[] = {
        {"ddraw_dc_made", APP_DDRAW_DC_MADE},
        {"ddraw_dc_busy", APP_DDRAW_DC_BUSY},
        {"ddraw_dc_system", APP_DDRAW_DC_SYSTEM},
        {"ddraw_dc_bare", APP_DDRAW_DC_BARE},
        {"ddraw_dc_primary", APP_DDRAW_DC_PRIMARY},
        {"ddraw_dc_other_formats", APP_DDRAW_DC_OTHER_FORMATS},
        {"ddraw_dc_ended", APP_DDRAW_DC_ENDED},
        {"ddraw_dc_stack_balance", APP_DDRAW_DC_STACK_BALANCE},
    };

    run_self_checking_application(context, ddraw_dc_checks,
                                  sizeof(ddraw_dc_checks) / sizeof(ddraw_dc_checks[0]));
}

/* ddraw.flip_shown: the same program held at its first flip, its frame the flip's alone. */
static void run_ddraw_flip_shown_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_flip_shown_checks[] = {
        {"ddraw_flip_made", APP_DDRAW_FLIP_MADE},
        {"ddraw_flip_drawn", APP_DDRAW_FLIP_DRAWN},
        {"ddraw_flip_ended", APP_DDRAW_FLIP_ENDED},
        {"ddraw_flip_stack_balance", APP_DDRAW_FLIP_STACK_BALANCE},
    };

    frame_scene = "flip_shown";
    frame_captured = false;
    frame_held = true;
    user32_on_settled(capture_frame);
    run_self_checking_application(context, ddraw_flip_shown_checks,
                                  sizeof(ddraw_flip_shown_checks) /
                                      sizeof(ddraw_flip_shown_checks[0]));
    user32_on_settled(NULL);
    qemu_test_check("frame_captured", frame_captured);
}

/*
 * ddraw.flip_paced: the same program's flips one after another, which it times.
 * It holds no frame, as a picture is taken on the host's time, and this runs on
 * the guest's.
 */
static void run_ddraw_flip_paced_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_flip_paced_checks[] = {
        {"ddraw_flip_made", APP_DDRAW_FLIP_MADE},
        {"ddraw_flip_paced", APP_DDRAW_FLIP_PACED},
        {"ddraw_flip_ended", APP_DDRAW_FLIP_ENDED},
        {"ddraw_flip_stack_balance", APP_DDRAW_FLIP_STACK_BALANCE},
    };

    run_self_checking_application(context, ddraw_flip_paced_checks,
                                  sizeof(ddraw_flip_paced_checks) /
                                      sizeof(ddraw_flip_paced_checks[0]));
}

/* FlipToGDISurface's desktop, held as the screen shows it (ADR-490). */
static void run_ddraw_gdi_shown_suite(const SuiteContext *context)
{
    static const AppCheck ddraw_gdi_shown_checks[] = {
        {"ddraw_gdi_chain_front", APP_DDRAW_GDI_CHAIN_FRONT},
        {"ddraw_gdi_flipped_to", APP_DDRAW_GDI_FLIPPED_TO},
        {"ddraw_gdi_ended", APP_DDRAW_GDI_ENDED},
        {"ddraw_gdi_stack_balance", APP_DDRAW_GDI_STACK_BALANCE},
    };

    frame_scene = "gdi_shown";
    frame_captured = false;
    frame_held = true;
    user32_on_settled(capture_frame);
    run_self_checking_application(context, ddraw_gdi_shown_checks,
                                  sizeof(ddraw_gdi_shown_checks) /
                                      sizeof(ddraw_gdi_shown_checks[0]));
    user32_on_settled(NULL);
    qemu_test_check("frame_captured", frame_captured);
}

/*
 * MVP-2 (TG23): two processes' windows at once. The lower program waits for
 * messages until it is asked to close; each round, the upper one comes up
 * over it and goes away, by closing itself or by faulting. Scene C is the
 * desktop with both up, hashed once everything has settled; scene D is the
 * desktop after the first upper window has gone, hashed when nothing can run
 * but the lower program waiting again, which is the controller's turn. Every
 * round after the first is another process launched while the lower one
 * lives.
 */
typedef struct
{
    const char *scene_c;
    const char *scene_d;
    uint32_t rounds;
    bool upper_faults;
    /* Windows 95 programs report an exit code; the fixture, its checks. */
    bool status_bits;
    bool held;
} Mvp2Variant;

static const StatusCheck overlap_upper_checks[] = {
    {"mvp2_upper_class", APP_GUI_OVERLAP_CLASS},
    {"mvp2_upper_painted", APP_GUI_OVERLAP_PAINTED},
    {"mvp2_upper_found_other", APP_GUI_OVERLAP_FOUND_OTHER},
    {"mvp2_upper_posted_other", APP_GUI_OVERLAP_POSTED_OTHER},
    {"mvp2_upper_other_kept", APP_GUI_OVERLAP_OTHER_KEPT},
    {"mvp2_upper_on_top", APP_GUI_OVERLAP_ON_TOP},
    {"mvp2_upper_invalidated_other", APP_GUI_OVERLAP_INVALIDATED_OTHER},
};

#define OVERLAP_UPPER_CHECKS_LEN (sizeof(overlap_upper_checks) / sizeof(overlap_upper_checks[0]))

static const StatusCheck overlap_lower_checks[] = {
    {"mvp2_lower_class", APP_GUI_OVERLAP_CLASS},
    {"mvp2_lower_painted", APP_GUI_OVERLAP_PAINTED},
    {"mvp2_lower_repainted", APP_GUI_OVERLAP_REPAINTED},
    {"mvp2_lower_posts_arrived", APP_GUI_OVERLAP_POSTS_ARRIVED},
    {"mvp2_lower_activation", APP_GUI_OVERLAP_ACTIVATION},
};

#define OVERLAP_LOWER_CHECKS_LEN (sizeof(overlap_lower_checks) / sizeof(overlap_lower_checks[0]))

static const Mvp2Variant *mvp2_variant;
static bool mvp2_scene_c_captured;

/* Scene C: only once both windows are up and nothing is left to draw. */
static bool capture_scene_c(void)
{
    const GfxSurface *surface = display_desktop();

    if (surface == NULL || user32_visible_windows() != 2) {
        return false;
    }

    mvp2_scene_c_captured = true;
    gfx_suites_report_frame(mvp2_variant->scene_c, surface);

    return true;
}

static void report_mvp2_process(const Win32Process *process, const StatusCheck *checks,
                                size_t checks_len, const char *exit_check)
{
    if (mvp2_variant->status_bits) {
        report_status_checks(checks, checks_len, process_exit_code_of(process));
    } else {
        qemu_test_check(exit_check, process_exit_code_of(process) == 0);
    }
}

static const StatusCheck foreign_owner_checks[] = {
    {"foreign_owner_activated", APP_FOREIGN_OWNER_ACTIVATED},
    {"foreign_owner_focused", APP_FOREIGN_OWNER_FOCUSED},
    {"foreign_owner_moved", APP_FOREIGN_OWNER_MOVED},
};

static const StatusCheck foreign_mover_checks[] = {
    {"foreign_mover_found", APP_FOREIGN_MOVER_FOUND},
    {"foreign_mover_placed", APP_FOREIGN_MOVER_PLACED},
    {"foreign_mover_foreground", APP_FOREIGN_MOVER_FOREGROUND},
};

/*
 * A window's owner waits for its messages while a second process, which has
 * a window of its own in front, brings the owner's to the front: the owner
 * hears of it by notices, and the second process reads it back (ADR-172).
 */
static void run_gui_foreign_checks(const SuiteContext *context, bool held)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *owner = spawn_named(context, first_program);

    if (owner == NULL) {
        qemu_test_check("foreign_spawned", false);
        return;
    }
    process_queue(owner);
    scheduler_run();

    bool owner_waited = process_outcome(owner) == ProcessStalled;
    Win32Process *mover = spawn_named(context, second_program);

    if (mover == NULL) {
        qemu_test_check("foreign_spawned", false);
        return;
    }
    process_queue(mover);
    scheduler_run();
    qemu_test_check("foreign_mover_exited", process_outcome(mover) == ProcessExited);
    report_status_checks(foreign_mover_checks,
                         sizeof(foreign_mover_checks) / sizeof(foreign_mover_checks[0]),
                         process_exit_code_of(mover));
    process_reap(mover);

    /* The owner's window where it went, drawn by its own thread once it was told to look. */
    if (display_desktop() != NULL) {
        gfx_suites_report_frame("foreign_window", display_desktop());
        if (held) {
            gfx_suites_wait_for_capture("foreign_window");
        }
    }

    owner_waited = owner_waited && process_outcome(owner) == ProcessStalled;
    qemu_test_check("foreign_owner_waited", owner_waited);
    qemu_test_check("foreign_close_requested", user32_request_close(process_id(owner)) == 1);
    scheduler_run();
    qemu_test_check("foreign_owner_exited", process_outcome(owner) == ProcessExited);
    report_status_checks(foreign_owner_checks,
                         sizeof(foreign_owner_checks) / sizeof(foreign_owner_checks[0]),
                         process_exit_code_of(owner));
    check_reaped(context, &owner, 1, baseline);
    qemu_test_check("gui_released", gui_nothing_live());
}

/*
 * The owner's window moved by another process while that one's window covers
 * a corner of its frame, and not brought forward: only the move's own repair,
 * left owed for the owner's thread, draws that corner at the window's new
 * place (ADR-172). The frame is held while both wait, before anything closes.
 */
static void run_gui_foreign_stay_checks(const SuiteContext *context, bool held)
{
    static const StatusCheck stay_mover_checks[] = {
        {"foreign_mover_found", APP_FOREIGN_MOVER_FOUND},
        {"foreign_mover_placed", APP_FOREIGN_MOVER_PLACED},
    };
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *owner = spawn_named(context, first_program);

    if (owner == NULL) {
        qemu_test_check("foreign_spawned", false);
        return;
    }
    process_queue(owner);
    scheduler_run();

    Win32Process *mover = spawn_named(context, second_program);

    if (mover == NULL) {
        qemu_test_check("foreign_spawned", false);
        return;
    }
    process_queue(mover);
    scheduler_run();
    qemu_test_check("foreign_both_waiting", process_outcome(owner) == ProcessStalled &&
                                                process_outcome(mover) == ProcessStalled);
    if (display_desktop() != NULL) {
        gfx_suites_report_frame("foreign_moved", display_desktop());
        if (held) {
            gfx_suites_wait_for_capture("foreign_moved");
        }
    }

    qemu_test_check("foreign_close_requested", user32_request_close(process_id(mover)) == 1 &&
                                                   user32_request_close(process_id(owner)) == 1);
    scheduler_run();
    qemu_test_check("foreign_mover_exited", process_outcome(mover) == ProcessExited);
    report_status_checks(stay_mover_checks,
                         sizeof(stay_mover_checks) / sizeof(stay_mover_checks[0]),
                         process_exit_code_of(mover));
    qemu_test_check("foreign_owner_exited", process_outcome(owner) == ProcessExited);

    Win32Process *both[] = {mover, owner};

    check_reaped(context, both, 2, baseline);
    qemu_test_check("gui_released", gui_nothing_live());
}

/* The boot's program on a console it shows, with its view, run until neither can go on. */
static Win32Process *start_shown_program(const SuiteContext *context)
{
    const BootObject *application = boot_objects_application(context->catalog);
    Win32Process *program = NULL;
    pe_error_t error = PeOk;

    if (application == NULL ||
        process_spawn_shown(context->catalog, context->allocator, application, NULL, true, &program,
                            &error) != ProcessSpawnOk) {
        qemu_test_check("console_spawned", false);
        return NULL;
    }
    inspect(program);
    process_queue(program);
    scheduler_run();
    qemu_test_check("console_waiting",
                    process_outcome(program) == ProcessStalled && programs_running_count() == 2);

    return program;
}

/* The host's keys, typed into the window that has the focus, and all they wake run. */
static void type_host_keys(void)
{
    InputEvent stale;

    /* Whatever the devices said before the test is not its input. */
    while (input_ring_pop(input_system_ring(), &stale)) {
    }
    input_suites_await_host();
    user32_route_input();
    scheduler_run();
}

/* The window, as the view drew the console. */
static void report_console_frame(const char *scene, bool held)
{
    if (display_desktop() != NULL) {
        gfx_suites_report_frame(scene, display_desktop());
        if (held) {
            gfx_suites_wait_for_capture(scene);
        }
    }
}

/*
 * A program left waiting is ended by the controller; the view is told that
 * its console has gone, closes its window on its own thread (ADR-322), and
 * nothing of either is left.
 */
static void finish_shown_program(const SuiteContext *context, Win32Process *program,
                                 PhysSnapshot baseline)
{
    if (process_outcome(program) == ProcessStalled) {
        process_terminate(program, 0);
        scheduler_run();
    }
    check_view_ended();
    end_others(program);
    check_reaped(context, &program, 1, baseline);
    qemu_test_check("objects_released", consoles_live() == 0);
    qemu_test_check("gui_released", gui_nothing_live());
}

/*
 * A console program shown with its window, left waiting to read once it has
 * written: the window holds what its console does, drawn by the view.
 */
static void run_console_glyphs_checks(const SuiteContext *context, bool held)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *program = start_shown_program(context);

    if (program == NULL) {
        return;
    }
    report_console_frame("console_glyphs", held);
    finish_shown_program(context, program, baseline);
}

static const StatusCheck console_keys_checks[] = {
    {"keys_refused", APP_KEYS_REFUSED},
    {"keys_records", APP_KEYS_RECORDS},
    {"keys_stack_balance", APP_KEYS_STACK_BALANCE},
};

static const StatusCheck console_keys_ctrl_checks[] = {
    {"keys_refused", APP_KEYS_REFUSED},
    {"keys_records", APP_KEYS_RECORDS},
    {"keys_ctrl_event", APP_KEYS_CTRL_EVENT},
    {"keys_view_kept", APP_KEYS_VIEW_KEPT},
    {"keys_stack_balance", APP_KEYS_STACK_BALANCE},
};

/*
 * A console program shown with its window reads the records the keys typed
 * into the window make: the host's keys reach the view, which hands them to
 * the console (ADR-171), and the program reads them and ends.
 */
static void run_console_keys_checks(const SuiteContext *context, const StatusCheck *checks,
                                    size_t checks_len)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *program = start_shown_program(context);

    if (program == NULL) {
        return;
    }
    type_host_keys();
    qemu_test_check("keys_program_exited", process_outcome(program) == ProcessExited);
    report_status_checks(checks, checks_len, process_exit_code_of(program));
    finish_shown_program(context, program, baseline);
}

/*
 * A line typed into a console's window, edited and echoed as it is typed,
 * read by the program, which then waits to read again: the window holds the
 * echo.
 */
static void run_console_typed_checks(const SuiteContext *context, bool held)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *program = start_shown_program(context);

    if (program == NULL) {
        return;
    }
    type_host_keys();
    qemu_test_check("typed_waiting_again", process_outcome(program) == ProcessStalled);
    report_console_frame("console_typed", held);
    finish_shown_program(context, program, baseline);
}

static void run_gui_mvp2_checks(const SuiteContext *context, const Mvp2Variant *variant)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    bool rounds_ran = true;
    bool lower_waited = true;
    bool scene_d_captured = false;

    mvp2_variant = variant;
    mvp2_scene_c_captured = false;
    scheduler_reset_stats();

    Win32Process *lower = spawn_named(context, first_program);

    if (lower == NULL) {
        qemu_test_check("mvp2_spawned", false);
        return;
    }

    process_queue(lower);
    scheduler_run();
    lower_waited = process_outcome(lower) == ProcessStalled;

    for (uint32_t round = 0; round < variant->rounds && rounds_ran; round++) {
        Win32Process *upper = spawn_named(context, second_program);

        if (upper == NULL) {
            rounds_ran = false;
            break;
        }

        if (round == 0) {
            user32_on_settled(capture_scene_c);
        }
        process_queue(upper);
        scheduler_run();
        user32_on_settled(NULL);

        if (round == 0 && display_desktop() != NULL) {
            scene_d_captured = true;
            gfx_suites_report_frame(variant->scene_d, display_desktop());
            if (variant->held) {
                gfx_suites_wait_for_capture(variant->scene_d);
            }
        }

        process_outcome_t expected = variant->upper_faults ? ProcessFaulted : ProcessExited;

        rounds_ran = process_outcome(upper) == expected;
        if (!variant->upper_faults) {
            report_mvp2_process(upper, overlap_upper_checks, OVERLAP_UPPER_CHECKS_LEN,
                                "mvp2_upper_exit");
        }
        process_reap(upper);

        lower_waited = lower_waited && process_outcome(lower) == ProcessStalled;
    }

    qemu_test_check("mvp2_rounds", rounds_ran);
    qemu_test_check("mvp2_lower_waited", lower_waited);
    qemu_test_check("mvp2_scenes", mvp2_scene_c_captured && scene_d_captured);
    qemu_test_check("mvp2_close_requested", user32_request_close(process_id(lower)) == 1);

    scheduler_run();

    qemu_test_check("mvp2_lower_exited", process_outcome(lower) == ProcessExited);
    report_mvp2_process(lower, overlap_lower_checks, OVERLAP_LOWER_CHECKS_LEN, "mvp2_lower_exit");
    check_reaped(context, &lower, 1, baseline);
    qemu_test_check("gui_released", gui_nothing_live());
}

static const Mvp2Variant mvp2_fixtures = {"mvp2_c", "mvp2_d", 2, false, true, false};
static const Mvp2Variant mvp2_fixtures_held = {"mvp2_c", "mvp2_d", 2, false, true, true};
static const Mvp2Variant mvp2_fault = {"mvp2_fault_c", "mvp2_fault_d", 1, true, true, false};
static const Mvp2Variant mvp2_u02paint = {"mvp2_u02_c", "mvp2_u02_d", 1, false, false, false};

/*
 * A window program clicked or typed into by the host (ADR-083, ADR-088). It
 * runs until it waits in GetMessageA; then the host injects its script,
 * which the router takes at this safe point, and the program runs until it
 * waits again. Its windows are then asked to close, and what it made of the
 * input is its exit code, which the test holds to what the program says
 * the input means. The frame is reported as @p scene.
 */
/* A key pressed and let go, as the keyboard sends it: HID usages, as the decoders give them. */
static void press_key(uint16_t usage)
{
    InputEvent event;

    memset(&event, 0, sizeof(event));
    event.type = InputKey;
    event.u.key.usage = usage;
    event.u.key.pressed = 1;
    (void) input_ring_push(input_system_ring(), &event);
    event.u.key.pressed = 0;
    (void) input_ring_push(input_system_ring(), &event);
}

/*
 * As run_gui_input_checks, but a program still waiting once asked to close
 * has a question up, which @p answer answers, key by key: Notepad asks
 * whether to save what was typed.
 */
/* A box's text on one line, CR, LF and a tab shown as ~, ^ and >, as the probes trace them. */
static void serial_write_visible_line(const char *text)
{
    char shown[GUI_CLICK_TITLE_SIZE];
    size_t length = 0;

    for (; *text != '\0' && length + 1 < sizeof(shown); text++) {
        shown[length++] = *text == '\r' ? '~' : *text == '\n' ? '^' : *text == '\t' ? '>' : *text;
    }
    shown[length] = '\0';
    serial_write_line(shown);
}

static void write_bar(const char *name, const GuiScrollBar *bar)
{
    serial_write(name);
    serial_write_dec((uint32_t) bar->min);
    serial_write(",");
    serial_write_dec((uint32_t) bar->max);
    serial_write(",");
    serial_write_dec(bar->page);
    serial_write(",");
    serial_write_dec((uint32_t) bar->pos);
}

/* Where a child's bars are, as GetScrollInfo would say: min, max, page, pos. */
static void report_child_scroll(uint32_t shown_child)
{
    GuiScrollBar bars[2];

    if (shown_child == 0 || !user32_top_window_child_scroll(shown_child, bars)) {
        return;
    }
    serial_write("GUI_CHILD_SCROLL: id=");
    serial_write_hex8(shown_child);
    write_bar(" v=", &bars[1]);
    write_bar(" h=", &bars[0]);
    serial_write_line("");
}

static void run_gui_input_answered(const SuiteContext *context, const char *scene, bool held,
                                   uint32_t shown_child, const uint16_t *answer,
                                   uint32_t answer_length)
{
    char title[GUI_CLICK_TITLE_SIZE];

    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *process = spawn_named(context, first_program);
    InputEvent stale;

    if (process == NULL) {
        qemu_test_check("click_spawned", false);
        return;
    }

    process_queue(process);
    scheduler_run();
    qemu_test_check("click_program_waited", process_outcome(process) == ProcessStalled);

    /* Whatever the devices said before the test is not its input. */
    while (input_ring_pop(input_system_ring(), &stale)) {
    }

    input_suites_await_host();
    user32_route_input();
    scheduler_run();
    qemu_test_check("click_program_waited_again", process_outcome(process) == ProcessStalled);

    if (user32_top_window_title(title, sizeof(title))) {
        serial_write("GUI_TOP_WINDOW: title=");
        serial_write_line(title);
    }
    if (shown_child != 0 && user32_top_window_child_text(shown_child, title, sizeof(title))) {
        serial_write("GUI_CHILD_TEXT: id=");
        serial_write_hex8(shown_child);
        serial_write(" text=");
        serial_write_visible_line(title);
    }
    report_child_scroll(shown_child);
    if (display_desktop() != NULL) {
        gfx_suites_report_frame(scene, display_desktop());
        if (held) {
            gfx_suites_wait_for_capture(scene);
        }
    }

    qemu_test_check("click_close_requested", user32_request_close(process_id(process)) == 1);

    scheduler_run();
    if (answer_length != 0 && process_outcome(process) == ProcessStalled) {
        for (uint32_t index = 0; index < answer_length; index++) {
            press_key(answer[index]);
        }
        user32_route_input();
        scheduler_run();
    }

    qemu_test_check("click_program_exited", process_outcome(process) == ProcessExited);
    process_report_exit(process);
    check_reaped(context, &process, 1, baseline);
    qemu_test_check("gui_released", gui_nothing_live());
}

static void run_gui_input_checks(const SuiteContext *context, const char *scene, bool held,
                                 uint32_t shown_child)
{
    run_gui_input_answered(context, scene, held, shown_child, NULL, 0);
}

/*
 * Alt+Space typed into a console's window opens its system menu, the
 * console window's own items in it (K03); the frame is held with the menu
 * open, which Escape, twice, then closes before the run ends.
 */
static void run_console_menu_checks(const SuiteContext *context, bool held)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *program = start_shown_program(context);

    if (program == NULL) {
        return;
    }
    type_host_keys();
    qemu_test_check("menu_view_waiting", programs_running_count() == 2);
    report_console_frame("console_menu", held);

    for (uint32_t index = 0; index < KEYBOARD_MENU_ESCAPE_LEN; index++) {
        press_key(keyboard_menu_escape[index]);
    }
    user32_route_input();
    scheduler_run();
    qemu_test_check("menu_closed",
                    process_outcome(program) == ProcessStalled && programs_running_count() == 2);
    finish_shown_program(context, program, baseline);
}

/*
 * The program ended while its window's menu is open: the view's thread is
 * in the menu's loop, where no posted message reaches it, so it is told
 * nothing and goes with its console, as a view always did (ADR-322).
 */
static void run_console_menu_ended_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *program = start_shown_program(context);

    if (program == NULL) {
        return;
    }
    type_host_keys();
    qemu_test_check("menu_view_waiting", programs_running_count() == 2);
    finish_shown_program(context, program, baseline);
}

/* Notepad's window title and its box's text, as the controller sees them. */
static void report_notepad(void)
{
    char text[GUI_CLICK_TITLE_SIZE];

    if (user32_top_window_title(text, sizeof(text))) {
        serial_write("GUI_TOP_WINDOW: title=");
        serial_write_line(text);
    }
    if (user32_top_window_child_text(NOTEPAD_EDIT_ID, text, sizeof(text))) {
        serial_write("GUI_CHILD_TEXT: id=");
        serial_write_hex8(NOTEPAD_EDIT_ID);
        serial_write(" text=");
        serial_write_visible_line(text);
    }
}

/*
 * Notepad's exit (T10): the boot's drive is started first, as the runtime
 * kernel starts it; Notepad opens the file its command line names and
 * shows it; the host types at its start and saves it with File, Save;
 * closed, Notepad has nothing to ask, and the program run after it reads the
 * file back and reports through its exit status (ADR-029). The servers end
 * before the reap, which holds the run to the memory there was before them.
 */
static void run_gui_notepad_file_checks(const SuiteContext *context)
{
    static const AppCheck note_checks[] = {
        {"note_saved", APP_NOTE_CHECK_SAVED},
        {"note_stack_balance", APP_NOTE_CHECK_STACK_BALANCE},
    };
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    ComponentBootReport report;
    component_boot_result_t list = suite_start_components(context, &report);
    Win32Process *processes[2] = {NULL, NULL};
    InputEvent stale;

    qemu_test_check("volume_offered", list == ComponentBootStarted && volume_ready('C'));
    processes[0] = spawn_named(context, first_program);
    if (processes[0] == NULL) {
        qemu_test_check("notepad_exited", false);
        return;
    }
    process_queue(processes[0]);
    scheduler_run();
    report_notepad();

    while (input_ring_pop(input_system_ring(), &stale)) {
    }
    input_suites_await_host();
    user32_route_input();
    scheduler_run();
    report_notepad();

    qemu_test_check("notepad_close_requested", user32_request_close(process_id(processes[0])) == 1);
    scheduler_run();
    qemu_test_check("notepad_exited", process_outcome(processes[0]) == ProcessExited);
    process_report_exit(processes[0]);

    processes[1] = spawn_named(context, second_program);
    if (processes[1] != NULL) {
        process_queue(processes[1]);
        scheduler_run();
    }
    report_app_checks(note_checks, sizeof(note_checks) / sizeof(note_checks[0]),
                      processes[1] != NULL && process_outcome(processes[1]) == ProcessExited
                          ? process_exit_code_of(processes[1])
                          : 0);

    end_others(NULL);
    qemu_test_check("volumes_released", volumes_live() == 0 && components_live() == 0);
    check_reaped(context, processes, processes[1] != NULL ? 2 : 1, baseline);
    qemu_test_check("gui_released", gui_nothing_live());
}

/*
 * Two programs and the clipboard between them, as a person uses them: the
 * first (Notepad) and then the second (the Calculator) wait on the screen,
 * and the host's input copies in the second and pastes in the first. Then
 * both are closed, the first answering its save prompt.
 */
static void run_gui_notepad_calc_checks(const SuiteContext *context)
{
    char text[GUI_CLICK_TITLE_SIZE];
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *processes[2] = {NULL, NULL};
    InputEvent stale;

    processes[0] = spawn_named(context, first_program);
    if (processes[0] != NULL) {
        process_queue(processes[0]);
        scheduler_run();
        processes[1] = spawn_named(context, second_program);
    }
    if (processes[1] == NULL) {
        qemu_test_check("pair_spawned", false);
        return;
    }

    process_queue(processes[1]);
    scheduler_run();
    qemu_test_check("pair_waited", process_outcome(processes[0]) == ProcessStalled &&
                                       process_outcome(processes[1]) == ProcessStalled);

    while (input_ring_pop(input_system_ring(), &stale)) {
    }

    input_suites_await_host();
    user32_route_input();
    scheduler_run();

    if (user32_top_window_title(text, sizeof(text))) {
        serial_write("GUI_TOP_WINDOW: title=");
        serial_write_line(text);
    }
    if (user32_top_window_child_text(NOTEPAD_EDIT_ID, text, sizeof(text))) {
        serial_write("GUI_CHILD_TEXT: id=");
        serial_write_hex8(NOTEPAD_EDIT_ID);
        serial_write(" text=");
        serial_write_visible_line(text);
    }
    if (display_desktop() != NULL) {
        gfx_suites_report_frame("notepad_calc", display_desktop());
    }

    qemu_test_check("pair_close_requested",
                    user32_request_close(process_id(processes[1])) == 1 &&
                        user32_request_close(process_id(processes[0])) == 1);
    scheduler_run();
    if (process_outcome(processes[0]) == ProcessStalled) {
        for (uint32_t index = 0; index < NOTEPAD_DONT_SAVE_LEN; index++) {
            press_key(notepad_dont_save[index]);
        }
        user32_route_input();
        scheduler_run();
    }

    qemu_test_check("pair_exited", process_outcome(processes[0]) == ProcessExited &&
                                       process_outcome(processes[1]) == ProcessExited);
    process_report_exit(processes[0]);
    process_report_exit(processes[1]);
    check_reaped(context, processes, 2, baseline);
    qemu_test_check("gui_released", gui_nothing_live());
}

/*
 * A window program the host closes with the mouse or the keyboard, as its
 * user would (ADR-096): after the input it has ended on its own, with no
 * window left to ask.
 */
static void run_gui_close_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *process = spawn_named(context, first_program);
    InputEvent stale;

    if (process == NULL) {
        qemu_test_check("close_spawned", false);
        return;
    }

    process_queue(process);
    scheduler_run();
    qemu_test_check("close_program_waited", process_outcome(process) == ProcessStalled);

    while (input_ring_pop(input_system_ring(), &stale)) {
    }

    input_suites_await_host();
    user32_route_input();
    scheduler_run();
    qemu_test_check("close_program_exited", process_outcome(process) == ProcessExited);
    qemu_test_check("close_no_window_left", user32_visible_windows() == 0);
    process_report_exit(process);
    check_reaped(context, &process, 1, baseline);
    qemu_test_check("gui_released", gui_nothing_live());
}

static const StatusCheck click_lower_checks[] = {
    {"click_lower_activated", APP_GUI_CLICK_ACTIVATED},
    {"click_lower_app_back", APP_GUI_CLICK_APP_BACK},
    {"click_lower_pressed", APP_GUI_CLICK_PRESSED},
    {"click_lower_repainted", APP_GUI_CLICK_REPAINTED},
    {"click_lower_on_top", APP_GUI_CLICK_STACKED},
};

#define CLICK_LOWER_CHECKS_LEN (sizeof(click_lower_checks) / sizeof(click_lower_checks[0]))

static const StatusCheck click_upper_checks[] = {
    {"click_upper_left_app", APP_GUI_CLICK_LEFT_APP},
    {"click_upper_deactivated", APP_GUI_CLICK_DEACTIVATED},
    {"click_upper_below", APP_GUI_CLICK_STACKED},
};

#define CLICK_UPPER_CHECKS_LEN (sizeof(click_upper_checks) / sizeof(click_upper_checks[0]))

/*
 * Two processes' windows, the lower one clicked by the host where the upper
 * one does not cover it (ADR-083). The click is taken by the lower one's
 * thread, which activates its window; the upper one's thread hears of it
 * as another application's doing. The frame is then the lower window on
 * top, whole.
 */
static void run_gui_click_activate_checks(const SuiteContext *context, bool held)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *processes[2] = {NULL, NULL};
    InputEvent stale;

    processes[0] = spawn_named(context, first_program);
    if (processes[0] != NULL) {
        process_queue(processes[0]);
        scheduler_run();
        processes[1] = spawn_named(context, second_program);
    }
    if (processes[1] == NULL) {
        qemu_test_check("click_spawned", false);
        return;
    }

    process_queue(processes[1]);
    scheduler_run();
    qemu_test_check("click_programs_waited", process_outcome(processes[0]) == ProcessStalled &&
                                                 process_outcome(processes[1]) == ProcessStalled);

    while (input_ring_pop(input_system_ring(), &stale)) {
    }

    input_suites_await_host();
    user32_route_input();
    scheduler_run();
    qemu_test_check("click_programs_waited_again",
                    process_outcome(processes[0]) == ProcessStalled &&
                        process_outcome(processes[1]) == ProcessStalled);
    if (display_desktop() != NULL) {
        gfx_suites_report_frame(GUI_CLICK_ACTIVATE_SCENE, display_desktop());
        if (held) {
            gfx_suites_wait_for_capture(GUI_CLICK_ACTIVATE_SCENE);
        }
    }

    qemu_test_check("click_close_requested",
                    user32_request_close(process_id(processes[0])) == 1 &&
                        user32_request_close(process_id(processes[1])) == 1);
    scheduler_run();

    qemu_test_check("click_programs_exited", process_outcome(processes[0]) == ProcessExited &&
                                                 process_outcome(processes[1]) == ProcessExited);
    report_status_checks(click_lower_checks, CLICK_LOWER_CHECKS_LEN,
                         process_exit_code_of(processes[0]));
    report_status_checks(click_upper_checks, CLICK_UPPER_CHECKS_LEN,
                         process_exit_code_of(processes[1]));
    check_reaped(context, processes, 2, baseline);
    qemu_test_check("gui_released", gui_nothing_live());
}

static const StatusCheck clip_first_checks[] = {
    {"clip_rules", APP_GUI_CLIP_RULES}, {"clip_set", APP_GUI_CLIP_SET},
    {"clip_made", APP_GUI_CLIP_MADE},   {"clip_owner", APP_GUI_CLIP_OWNER},
    {"clip_told", APP_GUI_CLIP_TOLD},
};

#define CLIP_FIRST_CHECKS_LEN (sizeof(clip_first_checks) / sizeof(clip_first_checks[0]))

static const StatusCheck clip_second_checks[] = {
    {"clip_held", APP_GUI_CLIP_HELD},       {"clip_read", APP_GUI_CLIP_READ},
    {"clip_emptied", APP_GUI_CLIP_EMPTIED}, {"clip_kept", APP_GUI_CLIP_KEPT},
    {"clip_box", APP_GUI_CLIP_BOX},         {"clip_left", APP_GUI_CLIP_LEFT},
};

#define CLIP_SECOND_CHECKS_LEN (sizeof(clip_second_checks) / sizeof(clip_second_checks[0]))

/*
 * Two processes and one clipboard: the first waits with its text there and
 * the clipboard open, then the second runs, takes it over, and empties it,
 * which tells the first one's window; both end on their own.
 */
static const StatusCheck controls_first_checks[] = {
    {"gui_controls_left_up", APP_GUI_CONTROLS_LEFT_UP},
};

#define CONTROLS_FIRST_CHECKS_LEN (sizeof(controls_first_checks) / sizeof(controls_first_checks[0]))

static const StatusCheck controls_second_checks[] = {
    {"gui_controls_bits", APP_GUI_CONTROLS_BITS},
    {"gui_controls_lists", APP_GUI_CONTROLS_LISTS},
    {"gui_controls_template", APP_GUI_CONTROLS_TEMPLATE},
    {"gui_controls_sb_ctl", APP_GUI_CONTROLS_SB_CTL},
    {"gui_controls_combo", APP_GUI_CONTROLS_COMBO},
    {"gui_controls_focus", APP_GUI_CONTROLS_FOCUS},
    {"gui_controls_icon", APP_GUI_CONTROLS_ICON},
    {"gui_controls_grip", APP_GUI_CONTROLS_GRIP},
    {"gui_controls_disabled", APP_GUI_CONTROLS_DISABLED},
    {"gui_controls_initial_focus", APP_GUI_CONTROLS_INITIAL_FOCUS},
    {"gui_controls_carry", APP_GUI_CONTROLS_CARRY},
    {"gui_controls_keep", APP_GUI_CONTROLS_KEEP},
    {"gui_controls_many", APP_GUI_CONTROLS_MANY},
    {"gui_controls_icon_named", APP_GUI_CONTROLS_ICON_NAMED},
    {"gui_controls_page_focus", APP_GUI_CONTROLS_PAGE_FOCUS},
    {"gui_controls_label_row", APP_GUI_CONTROLS_LABEL_ROW},
};

#define CONTROLS_SECOND_CHECKS_LEN                                                                 \
    (sizeof(controls_second_checks) / sizeof(controls_second_checks[0]))

/*
 * One program ends with a dialog up, keeping what is under it; then a second
 * runs, whose own dialog must find the slot free again.
 */
static void run_gui_controls_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *processes[2] = {NULL, NULL};

    processes[0] = spawn_named(context, first_program);
    if (processes[0] != NULL) {
        (void) process_start(processes[0]);
        processes[1] = spawn_named(context, second_program);
    }
    if (processes[1] == NULL) {
        qemu_test_check("controls_spawned", false);
        return;
    }

    (void) process_start(processes[1]);
    qemu_test_check("controls_programs_exited", process_outcome(processes[0]) == ProcessExited &&
                                                    process_outcome(processes[1]) == ProcessExited);
    report_status_checks(controls_first_checks, CONTROLS_FIRST_CHECKS_LEN,
                         process_exit_code_of(processes[0]));
    report_status_checks(controls_second_checks, CONTROLS_SECOND_CHECKS_LEN,
                         process_exit_code_of(processes[1]));
    check_reaped(context, processes, 2, baseline);
    qemu_test_check("gui_released", gui_nothing_live());
}

static const StatusCheck clip_formats_first_checks[] = {
    {"formats_set", APP_CLIPF_SET},       {"formats_refused", APP_CLIPF_REFUSED},
    {"formats_order", APP_CLIPF_ORDER},   {"formats_bytes", APP_CLIPF_BYTES},
    {"formats_bitmap", APP_CLIPF_BITMAP}, {"formats_names", APP_CLIPF_NAMES},
};

static const StatusCheck clip_formats_second_checks[] = {
    {"formats_kept", APP_CLIPS_KEPT},
    {"formats_read_bytes", APP_CLIPS_BYTES},
    {"formats_palette", APP_CLIPS_PALETTE},
    {"formats_read_bitmap", APP_CLIPS_BITMAP},
    {"formats_dib", APP_CLIPS_DIB},
    {"formats_from_bitmap", APP_CLIPS_FROM_BITMAP},
    {"formats_emptied", APP_CLIPS_EMPTIED},
    {"formats_read_names", APP_CLIPS_NAMES},
    {"formats_many", APP_CLIPS_MANY},
    {"formats_big", APP_CLIPS_BIG},
    {"formats_long_text", APP_CLIPS_LONG_TEXT},
};

static const StatusCheck ole_clipboard_first_checks[] = {
    {"ole_clip_set", APP_OLE_CLIPF_SET},
    {"ole_clip_rendered", APP_OLE_CLIPF_RENDERED},
    {"ole_clip_read_back", APP_OLE_CLIPF_READ_BACK},
    {"ole_clip_emptied_elsewhere", APP_OLE_CLIPF_EMPTIED_ELSEWHERE},
    {"ole_clip_flushed", APP_OLE_CLIPF_FLUSHED},
    {"ole_clip_uninitialized", APP_OLE_CLIPF_UNINITIALIZED},
};

static const StatusCheck ole_clipboard_second_checks[] = {
    {"ole_clip_read", APP_OLE_CLIPS_READ},
};

/* ADR-251: OLE's clipboard set by one program and read by the next. */
static void run_ole_clipboard_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *processes[2] = {NULL, NULL};

    processes[0] = spawn_named(context, first_program);
    if (processes[0] != NULL) {
        (void) process_start(processes[0]);
        processes[1] = spawn_named(context, second_program);
    }
    if (processes[1] == NULL) {
        qemu_test_check("ole_clip_spawned", false);
        return;
    }

    (void) process_start(processes[1]);
    qemu_test_check("ole_clip_programs_exited", process_outcome(processes[0]) == ProcessExited &&
                                                    process_outcome(processes[1]) == ProcessExited);
    report_status_checks(ole_clipboard_first_checks,
                         sizeof(ole_clipboard_first_checks) / sizeof(ole_clipboard_first_checks[0]),
                         process_exit_code_of(processes[0]));
    report_status_checks(ole_clipboard_second_checks,
                         sizeof(ole_clipboard_second_checks) /
                             sizeof(ole_clipboard_second_checks[0]),
                         process_exit_code_of(processes[1]));
    check_reaped(context, processes, 2, baseline);
    qemu_test_check("clip_released", user32_clipboard_owner() == 0 && !user32_clipboard_open());
    qemu_test_check("gui_released", gui_nothing_live());
}

/* ADR-249: the formats one program leaves there, read by the next. */
static void run_gui_clip_formats_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *processes[2] = {NULL, NULL};

    processes[0] = spawn_named(context, first_program);
    if (processes[0] != NULL) {
        (void) process_start(processes[0]);
        processes[1] = spawn_named(context, second_program);
    }
    if (processes[1] == NULL) {
        qemu_test_check("formats_spawned", false);
        return;
    }

    (void) process_start(processes[1]);
    qemu_test_check("formats_programs_exited", process_outcome(processes[0]) == ProcessExited &&
                                                   process_outcome(processes[1]) == ProcessExited);
    report_status_checks(clip_formats_first_checks,
                         sizeof(clip_formats_first_checks) / sizeof(clip_formats_first_checks[0]),
                         process_exit_code_of(processes[0]));
    report_status_checks(clip_formats_second_checks,
                         sizeof(clip_formats_second_checks) / sizeof(clip_formats_second_checks[0]),
                         process_exit_code_of(processes[1]));
    check_reaped(context, processes, 2, baseline);
    qemu_test_check("clip_released", user32_clipboard_owner() == 0 && !user32_clipboard_open());
    qemu_test_check("gui_released", gui_nothing_live());
}

static void run_gui_clipboard_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *processes[2] = {NULL, NULL};

    processes[0] = spawn_named(context, first_program);
    if (processes[0] != NULL) {
        process_queue(processes[0]);
        scheduler_run();
        qemu_test_check("clip_first_waited", process_outcome(processes[0]) == ProcessStalled);
        processes[1] = spawn_named(context, second_program);
    }
    if (processes[1] == NULL) {
        qemu_test_check("clip_spawned", false);
        return;
    }

    process_queue(processes[1]);
    scheduler_run();

    qemu_test_check("clip_programs_exited", process_outcome(processes[0]) == ProcessExited &&
                                                process_outcome(processes[1]) == ProcessExited);
    report_status_checks(clip_first_checks, CLIP_FIRST_CHECKS_LEN,
                         process_exit_code_of(processes[0]));
    report_status_checks(clip_second_checks, CLIP_SECOND_CHECKS_LEN,
                         process_exit_code_of(processes[1]));
    check_reaped(context, processes, 2, baseline);
    qemu_test_check("clip_released", user32_clipboard_owner() == 0 && !user32_clipboard_open());
    qemu_test_check("gui_released", gui_nothing_live());
}

/*
 * A program that makes a GUI query block. The gateway has to stop the kernel
 * before the block happens, so reaching the end of the run is the failure.
 */
static void run_gui_class_probe_checks(const SuiteContext *context)
{
    PhysRange stack;

    if (!start_program(context, &stack)) {
        qemu_test_check("process_exited", false);
        return;
    }

    syscall_allow_gui_class_probe(true);
    run_program(stack);
    syscall_allow_gui_class_probe(false);
    qemu_test_check("gui_class_enforced", false);
}
#endif

/*
 * The probe is private and only this suite allows it. A copy the probe could
 * not make comes back as a refusal, so the program runs to its exit whatever
 * it did to its memory.
 */
static void run_user_copy_lifetime_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);

    syscall_allow_copy_probe(true);
    Win32Process *process =
        run_status_program(context, copy_lifetime_checks, COPY_LIFETIME_CHECKS_LEN);
    syscall_allow_copy_probe(false);

    if (process != NULL) {
        check_reaped(context, &process, 1, baseline);
    }
}

static void run_handle_stale_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *process =
        run_status_program(context, handle_stale_checks, HANDLE_STALE_CHECKS_LEN);

    if (process != NULL) {
        check_reaped(context, &process, 1, baseline);
    }
}

/*
 * Nothing in the program blocks but a thread that finds the section held, and
 * every one of those is woken by the exit that hands it the section.
 */
static void run_thread_critsec_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *process = run_status_program(context, critsec_checks, CRITSEC_CHECKS_LEN);

    if (process == NULL) {
        return;
    }

    const SchedulerStats *stats = scheduler_stats();

    serial_write("DEBUG: sched blocks=");
    serial_write_dec(stats->blocks);
    serial_write(" wakes=");
    serial_write_dec(stats->wakes);
    serial_putc('\n');

    qemu_test_check("critsec_contended", stats->blocks > 0 && stats->wakes == stats->blocks);

    /*
     * The program deleted the one section it made, so none is left once it
     * ends, before the reap could give it back.
     */
    qemu_test_check("sections_released", sections_live() == 0);

    check_reaped(context, &process, 1, baseline);
}

/*
 * While the program's timed wait runs, its other thread waits for good, so
 * nothing at all can run: the controller idles, and the ticks that end the
 * wait arrive in its idle loop. None of them may find the kernel at work.
 */
static void run_thread_timeout_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);

    scheduler_reset_stats();

    Win32Process *process = spawn_named(context, BOOT_APPLICATION_MODULE_NAME);

    if (process == NULL) {
        qemu_test_check("thread_spawned", false);
        return;
    }

    process_outcome_t outcome = process_start(process);
    const SchedulerStats *stats = scheduler_stats();

    serial_write("DEBUG: sched ticks=");
    serial_write_dec(stats->ticks);
    serial_write(" idle_ticks=");
    serial_write_dec(stats->idle_ticks);
    serial_write(" kernel_ticks=");
    serial_write_dec(stats->kernel_ticks);
    serial_write(" timeouts=");
    serial_write_dec(stats->timeouts);
    serial_putc('\n');

    inspect(process);
    qemu_test_check("thread_exited", outcome == ProcessExited);
    qemu_test_check("sched_idled", stats->idle_ticks > 0);
    qemu_test_check("sched_timed_out", stats->timeouts > 0);
    qemu_test_check("timer_kernel_ticks", kernel_ticks_accounted(stats));
    report_status_checks(timeout_checks, TIMEOUT_CHECKS_LEN, process_exit_code());

    check_reaped(context, &process, 1, baseline);
}

/*
 * A timed wait whose deadline comes while another thread is in a long kernel
 * call ends before that call returns to ring 3 (ADR-351): the tick only notes
 * that the deadline has come, and the way back to ring 3 ends the wait. The
 * program's bits say what each thread saw.
 */
static void run_thread_timeout_busy_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);

    scheduler_reset_stats();

    Win32Process *process = spawn_named(context, BOOT_APPLICATION_MODULE_NAME);

    if (process == NULL) {
        qemu_test_check("thread_spawned", false);
        return;
    }

    process_outcome_t outcome = process_start(process);
    const SchedulerStats *stats = scheduler_stats();

    serial_write("DEBUG: sched ticks=");
    serial_write_dec(stats->ticks);
    serial_write(" window_ticks=");
    serial_write_dec(stats->window_ticks);
    serial_write(" timeouts=");
    serial_write_dec(stats->timeouts);
    serial_putc('\n');

    inspect(process);
    qemu_test_check("thread_exited", outcome == ProcessExited);
    qemu_test_check("sched_timed_out", stats->timeouts > 0);
    report_status_checks(timeout_busy_checks, TIMEOUT_BUSY_CHECKS_LEN, process_exit_code());

    check_reaped(context, &process, 1, baseline);
}

/*
 * A thread switched away inside the kernel by the kernel probe, as an
 * interrupt will switch it, keeps the kernel lock and gets back its x87 state
 * and the space it had loaded, its own or the kernel's (ADR-352). Twice three
 * switches, each to the sibling spinning in ring 3 and back at its tick; a
 * section no switch may cut makes none. Each switch away from the kernel
 * empties the TLB for whoever runs next.
 */
static void run_sched_kernel_switch_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);

    syscall_allow_kernel_probe(true);
    scheduler_reset_stats();

    Win32Process *process = spawn_named(context, BOOT_APPLICATION_MODULE_NAME);

    if (process == NULL) {
        syscall_allow_kernel_probe(false);
        qemu_test_check("thread_spawned", false);
        return;
    }

    process_outcome_t outcome = process_start(process);
    const SchedulerStats *stats = scheduler_stats();

    syscall_allow_kernel_probe(false);
    report_switches(stats);

    inspect(process);
    qemu_test_check("thread_exited", outcome == ProcessExited);
    /* The probe's six at least: a stress run's interrupts switch threads in the kernel too. */
    qemu_test_check("kswitch_preemptions", stats->kernel_preemptions >= 2U * APP_KSWITCH_TURNS);
    qemu_test_check("kswitch_flushed", stats->space_flushes >= APP_KSWITCH_TURNS);
    report_status_checks(kernel_switch_checks, KERNEL_SWITCH_CHECKS_LEN, process_exit_code());

    check_reaped(context, &process, 1, baseline);
}

/*
 * Threads that find the kernel lock held wait for it, lend the CPU to the
 * thread holding it, and get it in the order they came, one at a time
 * (ADR-350); each switch inside the kernel is the kernel probe's, the timer
 * masked so that no other comes between. Every waiter waits once, and is
 * handed the lock once.
 */
static void run_sched_kernel_lock_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);

    syscall_allow_kernel_probe(true);
    scheduler_reset_stats();

    Win32Process *process = spawn_named(context, BOOT_APPLICATION_MODULE_NAME);

    if (process == NULL) {
        syscall_allow_kernel_probe(false);
        qemu_test_check("thread_spawned", false);
        return;
    }

    irq_mask(PIT_IRQ_LINE);
    process_outcome_t outcome = process_start(process);
    irq_unmask(PIT_IRQ_LINE);
    syscall_allow_kernel_probe(false);

    const SchedulerStats *stats = scheduler_stats();

    report_switches(stats);

    inspect(process);
    qemu_test_check("thread_exited", outcome == ProcessExited);
    qemu_test_check("klock_counts", stats->kernel_preemptions == KERNEL_LOCK_TURNS &&
                                        stats->lock_waits == KERNEL_LOCK_TURNS &&
                                        stats->lock_handoffs == KERNEL_LOCK_TURNS);
    report_status_checks(kernel_lock_checks, KERNEL_LOCK_CHECKS_LEN, process_exit_code());

    check_reaped(context, &process, 1, baseline);
}

/*
 * A process stopped while one of its threads waits for the kernel lock,
 * behind a thread of another process (ADR-350): its thread leaves the queue
 * and is never handed the lock, and the other process's thread is. The two
 * threads wait once each, and the lock is handed on once.
 */
static void run_sched_kernel_lock_exit_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *processes[2];

    syscall_allow_kernel_probe(true);
    scheduler_reset_stats();

    processes[0] = spawn_named(context, BOOT_APPLICATION_MODULE_NAME);
    processes[1] = processes[0] != NULL ? spawn_named(context, NEXT_PROGRAM_NAME) : NULL;

    if (processes[1] == NULL) {
        syscall_allow_kernel_probe(false);
        qemu_test_check("thread_spawned", false);
        return;
    }

    process_queue(processes[0]);
    process_queue(processes[1]);
    irq_mask(PIT_IRQ_LINE);
    scheduler_run();
    irq_unmask(PIT_IRQ_LINE);
    syscall_allow_kernel_probe(false);

    const SchedulerStats *stats = scheduler_stats();

    report_switches(stats);

    inspect(processes[0]);
    qemu_test_check("klock_exit_stopped", process_outcome(processes[0]) == ProcessFailed);
    inspect(processes[1]);

    uint32_t status = process_exit_code();

    qemu_test_check("klock_exit_served",
                    process_outcome(processes[1]) == ProcessExited &&
                        APP_CHECKS_HAS_SIGNATURE(status) &&
                        (APP_CHECKS_BITS(status) & APP_KLOCK_EXIT_SERVED) != 0);
    qemu_test_check("klock_exit_counts", stats->kernel_preemptions == 2 && stats->lock_waits == 2 &&
                                             stats->lock_handoffs == 1);

    check_reaped(context, processes, 2, baseline);
}

/*
 * Ticks taken in a long kernel call count, the kernel's code running with
 * interrupts on (ADR-351): a second of copies by the real-time clock keeps
 * about a second of ticks, as the program sees them, and the kernel counts
 * the ticks it took inside the calls as its own.
 */
static void run_sched_kernel_time_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);

    scheduler_reset_stats();

    Win32Process *process = spawn_named(context, BOOT_APPLICATION_MODULE_NAME);

    if (process == NULL) {
        qemu_test_check("thread_spawned", false);
        return;
    }

    process_outcome_t outcome = process_start(process);
    const SchedulerStats *stats = scheduler_stats();

    serial_write("DEBUG: sched ticks=");
    serial_write_dec(stats->ticks);
    serial_write(" kernel_ticks=");
    serial_write_dec(stats->kernel_ticks);
    serial_putc('\n');

    inspect(process);
    qemu_test_check("thread_exited", outcome == ProcessExited);
    qemu_test_check("ktime_kernel_ticks", stats->kernel_ticks > 0 && kernel_ticks_accounted(stats));
    report_status_checks(kernel_time_checks, KERNEL_TIME_CHECKS_LEN, process_exit_code());

    check_reaped(context, &process, 1, baseline);
}

/*
 * A thread in a long kernel call is switched away when a tick ends its
 * quantum there, as in its own code (ADR-352): the spinners take turns while
 * the call lasts, each switch counted as one made inside the kernel, and the
 * spinners' own as preemptions.
 */
static void run_sched_kernel_preempt_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);

    scheduler_reset_stats();

    Win32Process *process = spawn_named(context, BOOT_APPLICATION_MODULE_NAME);

    if (process == NULL) {
        qemu_test_check("thread_spawned", false);
        return;
    }

    process_outcome_t outcome = process_start(process);
    const SchedulerStats *stats = scheduler_stats();

    report_switches(stats);

    inspect(process);
    qemu_test_check("thread_exited", outcome == ProcessExited);
    qemu_test_check("kpreempt_counted", stats->kernel_preemptions >= APP_KPREEMPT_TURNS &&
                                            kernel_ticks_accounted(stats) &&
                                            stats->space_loads == 0);
    report_status_checks(kernel_preempt_checks, KERNEL_PREEMPT_CHECKS_LEN, process_exit_code());

    check_reaped(context, &process, 1, baseline);
}

/*
 * The interlocked calls are one step against the program's own LOCK INC and
 * XCHG on the same value (ADR-353), with quanta so short that a thread is often
 * stopped in the middle of one: the suite cuts them for the run, and counts the
 * switches that a tick made in the program's own code.
 */
static void run_thread_interlocked_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);

    scheduler_reset_stats();

    Win32Process *process = spawn_named(context, BOOT_APPLICATION_MODULE_NAME);

    if (process == NULL) {
        qemu_test_check("thread_spawned", false);
        return;
    }

    scheduler_set_stress(INTERLOCKED_STRESS);
    process_outcome_t outcome = process_start(process);
    scheduler_set_stress(1);

    const SchedulerStats *stats = scheduler_stats();

    report_switches(stats);

    inspect(process);
    qemu_test_check("thread_exited", outcome == ProcessExited);
    qemu_test_check("interlocked_switched_in", stats->preemptions >= INTERLOCKED_SWITCHES);
    report_status_checks(interlocked_checks, INTERLOCKED_CHECKS_LEN, process_exit_code());

    check_reaped(context, &process, 1, baseline);
}

/*
 * Nobody gives the processor away here, so every thread that waited was
 * stopped by the tick's end or found one that was, inside.
 */
static void run_thread_critsec_fought_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);

    scheduler_reset_stats();

    Win32Process *process = spawn_named(context, BOOT_APPLICATION_MODULE_NAME);

    if (process == NULL) {
        qemu_test_check("thread_spawned", false);
        return;
    }

    scheduler_set_stress(PIT_STRESS_MAX);
    process_outcome_t outcome = process_start(process);
    scheduler_set_stress(1);

    const SchedulerStats *stats = scheduler_stats();

    serial_write("DEBUG: sched blocks=");
    serial_write_dec(stats->blocks);
    serial_write(" wakes=");
    serial_write_dec(stats->wakes);
    serial_putc('\n');

    inspect(process);
    qemu_test_check("thread_exited", outcome == ProcessExited);
    qemu_test_check("critsec_fought_over",
                    stats->blocks >= CRITSEC_FOUGHT_WAITS && stats->wakes == stats->blocks);
    report_status_checks(critsec_fought_checks, CRITSEC_FOUGHT_CHECKS_LEN, process_exit_code());

    check_reaped(context, &process, 1, baseline);
}

/*
 * Every kind of thread at once, quanta cut to a fifty-third of a tick
 * (ADR-354): each checks its own work, and the run has to have switched
 * threads inside the kernel, and had them wait for its lock, often enough to
 * mean something. Every frame comes back with the processes.
 */
static void run_sched_torture_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);

    scheduler_reset_stats();

    Win32Process *process = spawn_named(context, BOOT_APPLICATION_MODULE_NAME);

    if (process == NULL) {
        qemu_test_check("thread_spawned", false);
        return;
    }

    scheduler_set_stress(INTERLOCKED_STRESS);
    process_outcome_t outcome = process_start(process);
    scheduler_set_stress(1);

    const SchedulerStats *stats = scheduler_stats();

    report_switches(stats);

    inspect(process);
    qemu_test_check("thread_exited", outcome == ProcessExited);
    qemu_test_check("torture_switched_in",
                    stats->kernel_preemptions >= TORTURE_KERNEL_PREEMPTIONS &&
                        stats->lock_waits >= TORTURE_LOCK_WAITS);
    report_status_checks(torture_checks, TORTURE_CHECKS_LEN, process_exit_code());

    check_reaped(context, &process, 1, baseline);
}

/*
 * Both programs spin while they wait for their own workers, so the timer is
 * what moves every thread on, and the two processes' threads share one
 * queue.
 */
static void run_thread_processes_checks(const SuiteContext *context)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *processes[2];

    scheduler_reset_stats();

    processes[0] = spawn_named(context, BOOT_APPLICATION_MODULE_NAME);
    processes[1] = processes[0] != NULL ? spawn_named(context, NEXT_PROGRAM_NAME) : NULL;

    if (processes[1] == NULL) {
        qemu_test_check("thread_spawned", false);
        return;
    }

    process_queue(processes[0]);
    process_queue(processes[1]);
    scheduler_run();

    const SchedulerStats *stats = scheduler_stats();

    serial_write("DEBUG: sched switches=");
    serial_write_dec(stats->switches);
    serial_write(" preemptions=");
    serial_write_dec(stats->preemptions);
    serial_write(" space_loads=");
    serial_write_dec(stats->space_loads);
    serial_putc('\n');

    qemu_test_check("sched_preempted", stats->preemptions > 0);
    qemu_test_check("thread_processes_interleaved",
                    stats->space_loads >= THREAD_PROCESSES_SPACE_LOADS);

    for (size_t i = 0; i < 2; i++) {
        inspect(processes[i]);
        qemu_test_check("thread_exited", process_outcome(processes[i]) == ProcessExited);
        report_status_checks(thread_checks, THREAD_CHECKS_LEN, process_exit_code());
    }

    check_reaped(context, processes, 2, baseline);
}

/*
 * The bad thread's process ends and takes nothing with it: the other
 * process's threads, queued with its own, all finish, and the kernel bytes
 * it wrote to still hold what they held. The kernel reads them through its
 * own identity mapping, not the one the write went through.
 */
static void run_thread_fault_isolated_checks(const SuiteContext *context)
{
    extern uint8_t kernel_image_start[];
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    Win32Process *processes[2];
    uint32_t before;
    uint32_t after;

    memcpy(&before, kernel_image_start, sizeof(before));
    qemu_test_check("fault_target_is_kernel",
                    (uint32_t) (uintptr_t) phys_to_virt(
                        (uint32_t) (uintptr_t) kernel_image_start) == APP_THREAD_FAULT_ADDRESS);

    scheduler_reset_stats();

    processes[0] = spawn_named(context, BOOT_APPLICATION_MODULE_NAME);
    processes[1] = processes[0] != NULL ? spawn_named(context, NEXT_PROGRAM_NAME) : NULL;

    if (processes[1] == NULL) {
        qemu_test_check("thread_spawned", false);
        return;
    }

    process_queue(processes[0]);
    process_queue(processes[1]);
    scheduler_run();

    memcpy(&after, kernel_image_start, sizeof(after));

    inspect(processes[0]);
    qemu_test_check("thread_faulted", process_outcome(processes[0]) == ProcessFaulted &&
                                          process_exception_code() == SCHED_ACCESS_VIOLATION &&
                                          process_exit_code() == PROCESS_ABNORMAL_EXIT_CODE);

    inspect(processes[1]);
    qemu_test_check("thread_exited", process_outcome(processes[1]) == ProcessExited);
    report_status_checks(thread_checks, THREAD_CHECKS_LEN, process_exit_code());

    qemu_test_check("fault_kernel_intact", after == before);
    qemu_test_check("boot_objects_intact", boot_objects_intact(context->catalog));

    check_reaped(context, processes, 2, baseline);
}

static void finish_step(const char *step)
{
    serial_write("DEBUG: finish step=");
    serial_write_line(step);
}

/*
 * A program run to its end on its own, which has to end the way the step
 * says and give everything back when it is reaped. One that exits has made
 * its KERNEL32 calls through the gate; the faulting one never gets that far.
 */
static void run_finish_program(const SuiteContext *context, const char *name,
                               process_outcome_t expected, uint32_t exit_code)
{
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    uint32_t calls_before = syscall_dispatch_count();

    scheduler_reset_stats();

    Win32Process *process = spawn_named(context, name);

    if (process == NULL) {
        qemu_test_check("finish_spawned", false);
        return;
    }

    process_outcome_t outcome = process_start(process);

    inspect(process);
    qemu_test_check("finish_ended",
                    outcome == expected && process_exit_code() == exit_code &&
                        (expected != ProcessExited || syscall_dispatch_count() > calls_before));

    check_reaped(context, &process, 1, baseline);
}

static void run_finish_line_checks(const SuiteContext *context)
{
    PhysSnapshot boot = phys_snapshot(context->allocator);

    finish_step("dll");
    run_finish_program(context, FINISH_D02_PROGRAM, ProcessExited, 0);
    finish_step("memory");
    run_finish_program(context, FINISH_MEMORY_PROGRAM, ProcessExited, 0);
    finish_step("fault");
    run_finish_program(context, FINISH_FAULT_PROGRAM, ProcessFaulted, PROCESS_ABNORMAL_EXIT_CODE);
    finish_step("after_fault");
    run_finish_program(context, BOOT_APPLICATION_MODULE_NAME, ProcessExited, 0);

    finish_step("isolation");
    first_program = FINISH_ISOLATION_FIRST;
    second_program = FINISH_ISOLATION_SECOND;
    run_isolation_checks(context);

    finish_step("preemption");
    first_program = FINISH_SPIN_PROGRAM;
    run_sched_preempt_checks(context, 1);

    finish_step("x87");
    first_program = FINISH_X87_PROGRAM;
    run_sched_x87_checks(context, false);

    finish_step("threads");
    first_program = FINISH_THREADS_PROGRAM;
    run_thread_api_checks(context, false);

    finish_step("tls");
    first_program = FINISH_TLS_PROGRAM;
    run_thread_tls_checks(context);

    first_program = BOOT_APPLICATION_MODULE_NAME;
    second_program = NEXT_PROGRAM_NAME;

    finish_step("t01thrd");
    run_finish_program(context, FINISH_T01_PROGRAM, ProcessExited, 0);
    finish_step("last");
    run_finish_program(context, FINISH_LAST_PROGRAM, ProcessExited, 0);

    PhysSnapshot end = phys_snapshot(context->allocator);

    report_phys("finish_end", end);
    qemu_test_check("finish_frames", phys_snapshot_equal(end, boot) && programs_count() == 0 &&
                                         no_program_current());
    qemu_test_check("boot_objects_intact", boot_objects_intact(context->catalog));
    qemu_test_check("sections_released", sections_live() == 0);
}

/*
 * The pool holds PROCESS_POOL_SIZE processes, and one more is refused without
 * taking anything. They are spawned ready and never run, which is as many
 * processes as can be alive at once; reaping them all gives back every frame.
 * Each leaves its console, which the kernel gives every console program it
 * starts, since there are fewer of those than of processes. And as many
 * refused because the machine has no memory keep no place in the pool.
 */
static void run_pool_full_checks(const SuiteContext *context)
{
    static Win32Process *spawned[PROCESS_POOL_SIZE];
    /* All the memory there is, each free piece of it in halves. */
    static PhysRange taken[512];
    PhysSnapshot baseline = phys_snapshot(context->allocator);
    size_t spawned_len = 0;
    pe_error_t error = PeOk;

    while (spawned_len < PROCESS_POOL_SIZE &&
           process_spawn_boot_object(context->catalog, context->allocator,
                                     BOOT_APPLICATION_MODULE_NAME, NULL, &spawned[spawned_len],
                                     &error) == ProcessSpawnOk) {
        process_leave_console(spawned[spawned_len]);
        spawned_len++;
    }

    serial_write("DEBUG: spawned=");
    serial_write_dec((uint32_t) spawned_len);
    serial_putc('\n');

    qemu_test_check("pool_filled",
                    spawned_len == PROCESS_POOL_SIZE && process_count() == PROCESS_POOL_SIZE);

    PhysSnapshot full = phys_snapshot(context->allocator);
    Win32Process *extra = NULL;
    process_spawn_error_t refused = process_spawn_boot_object(
        context->catalog, context->allocator, BOOT_APPLICATION_MODULE_NAME, NULL, &extra, &error);

    if (refused == ProcessSpawnPoolFull) {
        serial_write_line("PROCESS_SPAWN: refused reason=pool_full");
    }

    qemu_test_check("pool_refused",
                    refused == ProcessSpawnPoolFull && extra == NULL &&
                        process_count() == PROCESS_POOL_SIZE &&
                        phys_snapshot_equal(phys_snapshot(context->allocator), full));

    size_t left_mapped = 0;

    for (size_t i = 0; i < spawned_len; i++) {
        left_mapped += process_reap(spawned[i]);
    }

    qemu_test_check("pool_frames",
                    left_mapped == 0 && programs_count() == 0 &&
                        phys_snapshot_equal(phys_snapshot(context->allocator), baseline));

    size_t taken_len = 0;
    uint32_t without_memory = 0;

    for (uint32_t size = 0x20000000U; size >= PHYS_FRAME_SIZE; size /= 2U) {
        while (taken_len < sizeof(taken) / sizeof(taken[0]) &&
               phys_allocate_aligned_range(context->allocator, size, PHYS_FRAME_SIZE,
                                           &taken[taken_len]) == PhysOk) {
            taken_len++;
        }
    }
    for (uint32_t i = 0; i <= PROCESS_POOL_SIZE; i++) {
        without_memory += process_spawn_boot_object(context->catalog, context->allocator,
                                                    BOOT_APPLICATION_MODULE_NAME, NULL, &extra,
                                                    &error) == ProcessSpawnNoMemory;
    }
    while (taken_len > 0) {
        phys_release_range(context->allocator, taken[--taken_len]);
    }
    extra = NULL;

    bool again = process_spawn_boot_object(context->catalog, context->allocator,
                                           BOOT_APPLICATION_MODULE_NAME, NULL, &extra,
                                           &error) == ProcessSpawnOk &&
                 process_reap(extra) == 0;

    qemu_test_check("pool_without_memory",
                    without_memory == PROCESS_POOL_SIZE + 1U && again && process_count() == 0 &&
                        phys_snapshot_equal(phys_snapshot(context->allocator), baseline));
}

/*
 * Whatever a suite left of the program's address space goes when the suite
 * ends, with the kernel's directory loaded again. A program that was entered
 * has to have run under a directory of its own (ADR-054).
 *
 * Every region is released and every table freed, and the free memory has to
 * be exactly what it was before the space was created: the program's image,
 * its DLLs, its thread's stacks and block, its heap and whatever it forgot to
 * free included. No
 * page may be left mapped that the region map did not know about.
 */
static void finish_program(const SuiteContext *context)
{
    if (process_space() == NULL) {
        return;
    }

    /*
     * The program's own thread, whichever thread ran last: a child it started
     * may have run after it. What it started and left behind ends with it and
     * is collected first, so that nothing names the program when it is reaped.
     */
    const Thread *thread = process_primary_thread(process_current());

    if (thread == NULL) {
        thread = thread_current();
    }

    uint32_t tid = thread != NULL ? thread->tid : 0;
    KernelStack kernel_stack = thread != NULL ? thread->kernel_stack : (KernelStack) {0, 0};

    end_others(process_current());

    size_t left_mapped = reap_program();
    PhysSnapshot after = phys_snapshot_after(context->allocator);

    qemu_test_check("processes_released", programs_count() == 0);

    /*
     * The thread's slot is free and its kernel stack unmapped; that its frames
     * came back is part of space_destroyed, whose snapshot predates them.
     */
    if (tid != 0) {
        qemu_test_check("thread_destroyed",
                        thread_find(tid) == NULL && no_program_current() &&
                            !vm_lookup(paging_kernel_space(), kernel_stack.base, NULL, NULL));
    }

    if (second_thread_tid != 0) {
        qemu_test_check(
            "thread_second_destroyed",
            thread_find(second_thread_tid) == NULL &&
                !vm_lookup(paging_kernel_space(), second_thread_kernel_stack.base, NULL, NULL));
    }

    if (program_entered) {
        qemu_test_check("process_space",
                        program_space_loaded && cpu_read_cr3() == paging_kernel_space()->directory);
    }

    report_phys("space_created", space_baseline);
    report_phys("space_destroyed", after);
    report_kernel_stacks();

    qemu_test_check("space_destroyed",
                    left_mapped == 0 && phys_snapshot_equal(after, space_baseline));

    /*
     * Events, mappings and consoles are the machine's, and a program's handles and views went
     * with it.
     */
    qemu_test_check("objects_released", shared_objects_live(shared_objects_machine()) == 0 &&
                                            shared_views_live(shared_views_machine()) == 0 &&
                                            atoms_local_live(atoms_machine()) == 0 &&
                                            consoles_live() == 0);

#ifdef CONFIG_GUI
    /* Whatever the program left in the window system went with it (ADR-073). */
    qemu_test_check("gui_released", gui_nothing_live());
#endif
}

void suites_run(const char *name, const SuiteContext *context)
{
    if (component_suites_run(name, context)) {
        return;
    }

    if (strcmp(name, EXCEPTION_SUITE) == 0) {
        run_idt_dispatch_check();
    } else if (strcmp(name, FAULT_SUITE) == 0) {
        run_fault_report_check();
    } else if (strcmp(name, IRQ_DISPATCH_SUITE) == 0) {
        run_irq_dispatch_checks();
    } else if (strcmp(name, IRQ_SAVE_SUITE) == 0) {
        run_irq_save_checks();
    } else if (strcmp(name, IRQ_UNREGISTERED_SUITE) == 0) {
        run_irq_unregistered_check();
    } else if (strcmp(name, PAGE_FAULT_NULL_SUITE) == 0) {
        run_page_fault_null_check();
    } else if (strcmp(name, PAGE_FAULT_RESERVED_SUITE) == 0) {
        run_page_fault_reserved_check();
    } else if (strcmp(name, KERNEL_STACK_GUARD_SUITE) == 0) {
        run_kernel_stack_guard_check();
    } else if (strcmp(name, FAULT_THEN_RUN_SUITE) == 0) {
        run_fault_then_run_checks(context);
    } else if (strcmp(name, CONTEXT_SWITCH_SUITE) == 0) {
        run_context_switch_checks(context);
    } else if (strcmp(name, INPUT_MODULE_SUITE) == 0) {
        run_input_module_checks(context);
    } else if (strcmp(name, PHYS_SUITE) == 0) {
        run_phys_checks(context);
    } else if (strcmp(name, PHYS_HIGH_SUITE) == 0) {
        run_phys_high_checks(context);
    } else if (strcmp(name, RAM_CAP_SUITE) == 0) {
        run_ram_cap_checks(context);
    } else if (strcmp(name, CPU_VME_SUITE) == 0) {
        run_cpu_vme_checks();
    } else if (strcmp(name, PAGING_SUITE) == 0) {
        run_paging_checks(context);
    } else if (strcmp(name, MANY_MODULES_SUITE) == 0) {
        run_many_modules_checks(context);
    } else if (strcmp(name, BOOT_OBJECTS_SUITE) == 0) {
        run_boot_objects_checks(context);
    } else if (strcmp(name, BOOT_OBJECT_REUSE_SUITE) == 0) {
        run_object_reuse_checks(context);
    } else if (strcmp(name, PE_PARSE_SUITE) == 0) {
        run_pe_parse_checks(context);
    } else if (strcmp(name, PE_MAP_SUITE) == 0) {
        run_pe_map_checks(context);
    } else if (strcmp(name, PE_IMPORTS_SUITE) == 0) {
        run_pe_import_checks(context);
    } else if (strcmp(name, PE_HISTORICAL_IMPORTS_SUITE) == 0) {
        run_historical_import_checks(context);
    } else if (strcmp(name, WIN32_THREAD_SUITE) == 0) {
        run_thread_checks(context);
    } else if (strcmp(name, K32_EXIT_PROCESS_SUITE) == 0) {
        run_exit_process_checks(context);
    } else if (strcmp(name, K32_WRITE_FILE_SUITE) == 0) {
        run_write_file_checks(context);
    } else if (strcmp(name, K32_READ_FILE_SUITE) == 0) {
        run_read_file_checks(context);
    } else if (strcmp(name, K32_METADATA_SUITE) == 0) {
        run_metadata_checks(context);
    } else if (strcmp(name, K32_NLS_SUITE) == 0) {
        run_nls_checks(context);
    } else if (strcmp(name, K32_HANDLES_SUITE) == 0) {
        run_handles_checks(context);
    } else if (strcmp(name, K32_WIDECHAR_SUITE) == 0) {
        run_widechar_checks(context);
    } else if (strcmp(name, K32_VIRTUAL_ALLOC_SUITE) == 0) {
        run_virtual_alloc_checks(context);
    } else if (strcmp(name, K32_SYSINFO_SUITE) == 0) {
        run_sysinfo_checks(context);
    } else if (strcmp(name, K32_HEAP_SUITE) == 0) {
        run_heap_checks(context);
    } else if (strcmp(name, K32_GLOBAL_SUITE) == 0) {
        run_global_checks(context);
    } else if (strcmp(name, K32_VPROTECT_SUITE) == 0) {
        run_vprotect_checks(context);
    } else if (strcmp(name, K32_SEH_SUITE) == 0) {
        run_seh_checks(context);
    } else if (strcmp(name, K32_SEH_DISPATCH_SUITE) == 0) {
        run_seh_dispatch_checks(context);
    } else if (strcmp(name, K32_SEH_UNWIND_SUITE) == 0) {
        run_seh_unwind_checks(context);
    } else if (strcmp(name, K32_SEH_CONTINUE_SUITE) == 0) {
        run_seh_continue_checks(context);
    } else if (strcmp(name, K32_SEH_TOP_SUITE) == 0) {
        run_seh_top_checks(context);
    } else if (strcmp(name, PROCESS_FAULT_SEH_SUITE) == 0) {
        run_fault_seh_checks(context);
    } else if (strcmp(name, DLL_WINSPOOL_SUITE) == 0) {
        run_winspool_checks(context);
    } else if (strcmp(name, DLL_WINSPOOL_STUBS_SUITE) == 0) {
        run_winspool_stubs_checks(context);
    } else if (strcmp(name, DLL_NOT_INSTALLED_SUITE) == 0) {
        run_not_installed_checks(context);
    } else if (strcmp(name, DLL_VERSION_INFO_SUITE) == 0) {
        run_version_info_suite(context);
    } else if (strcmp(name, DLL_VERSION_W95_SUITE) == 0) {
        run_version_w95_suite(context);
    } else if (strcmp(name, DLL_VERSION_FIND_SUITE) == 0) {
        run_version_find_suite(context);
    } else if (strcmp(name, OLE_INIT_SUITE) == 0) {
        run_ole_init_checks(context);
    } else if (strcmp(name, OLE_SHELL_LINK_SUITE) == 0) {
        run_ole_shell_link_checks(context);
    } else if (strcmp(name, OLE_GUIDS_SUITE) == 0) {
        run_ole_guids_checks(context);
    } else if (strcmp(name, OLE_WORDPAD_SUITE) == 0) {
        run_ole_wordpad_checks(context);
    } else if (strcmp(name, OLE_CLASSES_SUITE) == 0) {
        run_ole_classes_checks(context);
    } else if (strcmp(name, OLE_MEMORY_SUITE) == 0) {
        run_ole_memory_checks(context);
    } else if (strcmp(name, OLE_DATA_SUITE) == 0) {
        run_ole_data_checks(context);
    } else if (strcmp(name, OLE_STORAGE_SUITE) == 0) {
        run_ole_storage_checks(context);
    } else if (strcmp(name, OLE_DRAG_SUITE) == 0) {
        run_ole_drag_checks(context);
    } else if (strcmp(name, OLE_OBJECTS_SUITE) == 0) {
        run_ole_objects_checks(context);
    } else if (strcmp(name, OLE_AUTOMATION_SUITE) == 0) {
        run_ole_automation_checks(context);
    } else if (strcmp(name, OLE_DIALOGS_SUITE) == 0) {
        run_ole_dialogs_checks(context);
    } else if (strcmp(name, K32_RING3_SUITE) == 0) {
        run_ring3_checks(context);
    } else if (strcmp(name, PROCESS_ISOLATION_SUITE) == 0) {
        run_isolation_checks(context);
    } else if (strcmp(name, SCHED_THREADS_SUITE) == 0) {
        run_sched_threads_checks(context);
    } else if (strcmp(name, SCHED_PROCESSES_SUITE) == 0) {
        run_sched_processes_checks(context);
    } else if (strcmp(name, SCHED_EXIT_WITH_WORKER_SUITE) == 0) {
        run_sched_early_end_checks(context, false);
    } else if (strcmp(name, SCHED_THREAD_FAULT_SUITE) == 0) {
        run_sched_early_end_checks(context, true);
    } else if (strcmp(name, SCHED_FAULT_OTHER_RUNS_SUITE) == 0) {
        run_sched_fault_other_runs_checks(context);
    } else if (strcmp(name, SCHED_X87_SUITE) == 0) {
        run_sched_x87_checks(context, false);
    } else if (strcmp(name, SCHED_X87_PREEMPT_SUITE) == 0) {
        run_sched_x87_checks(context, true);
    } else if (strcmp(name, SCHED_WAIT_SUITE) == 0) {
        run_sched_wait_checks(context, false);
    } else if (strcmp(name, SCHED_EXIT_WHILE_BLOCKED_SUITE) == 0) {
        run_sched_wait_checks(context, true);
    } else if (strcmp(name, SCHED_PREEMPT_SUITE) == 0) {
        run_sched_preempt_checks(context, 1);
    } else if (strcmp(name, SCHED_PREEMPT_PROCESSES_SUITE) == 0) {
        run_sched_preempt_checks(context, 2);
    } else if (strcmp(name, SCHED_PARK_STORM_SUITE) == 0) {
        run_sched_park_storm_checks(context);
    } else if (strcmp(name, TIMER_KERNEL_WORK_SUITE) == 0) {
        run_timer_kernel_work_checks();
    } else if (strcmp(name, IRQ_STRESS_SUITE) == 0) {
        run_irq_stress_checks(context);
    } else if (strcmp(name, TIMER_TICK_SUITE) == 0) {
        run_timer_tick_checks(context);
    } else if (strcmp(name, THREAD_API_SUITE) == 0) {
        run_thread_api_checks(context, false);
    } else if (strcmp(name, THREAD_EXIT_LAST_SUITE) == 0) {
        run_thread_api_checks(context, true);
    } else if (strcmp(name, THREAD_TIMEOUT_SUITE) == 0) {
        run_thread_timeout_checks(context);
    } else if (strcmp(name, THREAD_TIMEOUT_BUSY_SUITE) == 0) {
        run_thread_timeout_busy_checks(context);
    } else if (strcmp(name, SCHED_KERNEL_SWITCH_SUITE) == 0) {
        run_sched_kernel_switch_checks(context);
    } else if (strcmp(name, SCHED_KERNEL_LOCK_SUITE) == 0) {
        run_sched_kernel_lock_checks(context);
    } else if (strcmp(name, SCHED_KERNEL_LOCK_EXIT_SUITE) == 0) {
        run_sched_kernel_lock_exit_checks(context);
    } else if (strcmp(name, SCHED_KERNEL_TIME_SUITE) == 0) {
        run_sched_kernel_time_checks(context);
    } else if (strcmp(name, SCHED_KERNEL_PREEMPT_SUITE) == 0) {
        run_sched_kernel_preempt_checks(context);
    } else if (strcmp(name, THREAD_INTERLOCKED_SUITE) == 0) {
        run_thread_interlocked_checks(context);
    } else if (strcmp(name, SCHED_TORTURE_SUITE) == 0) {
        run_sched_torture_checks(context);
    } else if (strcmp(name, K32_LOAD_DATA_SUITE) == 0) {
        run_load_data_checks(context);
    } else if (strcmp(name, THREAD_TLS_SUITE) == 0) {
        run_thread_tls_checks(context);
    } else if (strcmp(name, THREAD_CRITSEC_SUITE) == 0) {
        run_thread_critsec_checks(context);
    } else if (strcmp(name, THREAD_CRITSEC_FOUGHT_SUITE) == 0) {
        run_thread_critsec_fought_checks(context);
    } else if (strcmp(name, THREAD_FAULT_ISOLATED_SUITE) == 0) {
        run_thread_fault_isolated_checks(context);
    } else if (strcmp(name, USER_COPY_LIFETIME_SUITE) == 0) {
        run_user_copy_lifetime_checks(context);
    } else if (strcmp(name, HANDLE_STALE_SUITE) == 0) {
        run_handle_stale_checks(context);
    } else if (strcmp(name, FINISH_LINE_SUITE) == 0) {
        run_finish_line_checks(context);
    } else if (strcmp(name, THREAD_PROCESSES_SUITE) == 0) {
        run_thread_processes_checks(context);
    } else if (strcmp(name, PROCESS_POOL_FULL_SUITE) == 0) {
        run_pool_full_checks(context);
    } else if (strcmp(name, PROCESS_SEQUENCE_SUITE) == 0) {
        run_sequence_checks(context);
    } else if (strcmp(name, K32_ENVIRONMENT_SUITE) == 0) {
        run_environment_checks(context);
    } else if (strcmp(name, K32_LSTR_SUITE) == 0) {
        run_lstr_checks(context);
    } else if (strcmp(name, K32_W95STUBS_SUITE) == 0) {
        run_w95stubs_checks(context);
    } else if (strcmp(name, ADVAPI32_W95STUBS_SUITE) == 0) {
        run_advapi32_w95stubs_checks(context);
    } else if (strcmp(name, K32_PERFCOUNTER_SUITE) == 0) {
        run_perfcounter_checks(context);
    } else if (strcmp(name, K32_PERFCOUNTER_TSC_SUITE) == 0) {
        run_perfcounter_tsc_checks(context);
    } else if (strcmp(name, K32_SYSTEM_LOCALES_SUITE) == 0) {
        run_system_locales_checks(context);
    } else if (strcmp(name, K32_SUSPEND_SUITE) == 0) {
        run_suspend_checks(context);
    } else if (strcmp(name, K32_MULDIV_SUITE) == 0) {
        run_muldiv_checks(context);
    } else if (strcmp(name, K32_BADPTR_SUITE) == 0) {
        run_badptr_checks(context);
    } else if (strcmp(name, K32_PRIVHEAP_SUITE) == 0) {
        run_privheap_checks(context);
    } else if (strcmp(name, K32_PROCSETUP_SUITE) == 0) {
        run_procsetup_checks(context);
    } else if (strcmp(name, PROCESS_SPAWN_SUITE) == 0) {
        run_spawn_checks(context);
    } else if (strcmp(name, PROCESS_SPAWN_CONTROL_SUITE) == 0) {
        run_spawn_control_checks(context);
    } else if (strcmp(name, K32_SYSMISC_SUITE) == 0) {
        run_sysmisc_checks(context);
    } else if (strcmp(name, K32_EVENTS_SUITE) == 0) {
        run_events_checks(context);
    } else if (strcmp(name, K32_TOOLHELP_SUITE) == 0) {
        run_toolhelp_checks(context);
    } else if (strcmp(name, K32_MAPPING_SUITE) == 0) {
        run_mapping_checks(context);
    } else if (strcmp(name, K32_STACK_SUITE) == 0) {
        run_stack_checks(context);
    } else if (strcmp(name, K32_ATOMS_SUITE) == 0) {
        run_atoms_checks(context);
    } else if (strcmp(name, K32_ORDINALS_SUITE) == 0) {
        run_ordinals_checks(context);
    } else if (strcmp(name, K32_THUNKS_SUITE) == 0) {
        run_thunks_checks(context);
    } else if (strcmp(name, K32_SELECTORS_SUITE) == 0) {
        run_selectors_checks(context);
    } else if (strcmp(name, ADVAPI32_REGISTRY_SUITE) == 0) {
        run_registry_checks(context);
    } else if (strcmp(name, K32_MAPPING_SHARED_SUITE) == 0) {
        run_mapping_shared_checks(context);
    } else if (strcmp(name, K32_SYSTIME_SUITE) == 0) {
        run_systime_checks(context);
    } else if (strcmp(name, K32_NLSMORE_SUITE) == 0) {
        run_nlsmore_checks(context);
    } else if (strcmp(name, K32_WORDPAD_SUITE) == 0) {
        run_k32_wordpad_checks(context);
    } else if (strcmp(name, K32_FILES2_SUITE) == 0) {
        run_files2_checks(context);
    } else if (strcmp(name, K32_CONSOLE_SUITE) == 0) {
        run_console_checks(context);
    } else if (strcmp(name, K32_CONSOLE_INPUT_SUITE) == 0) {
        run_console_input_checks(context);
    } else if (strcmp(name, K32_CONSOLE_LIFE_SUITE) == 0) {
        run_console_life_checks(context);
    } else if (strcmp(name, K32_CONSOLE_ORIGIN_SUITE) == 0) {
        run_console_origin_checks(context);
    } else if (strcmp(name, K32_CONSOLE_CTRL_SUITE) == 0) {
        run_console_ctrl_checks(context);
    } else if (strcmp(name, CONSOLE_SHOWN_SUITE) == 0) {
        run_console_shown_checks(context, false);
    } else if (strcmp(name, CONSOLE_SHOWN_INPUT_SUITE) == 0) {
        run_console_shown_checks(context, true);
    } else if (strcmp(name, K32_PRIVPROFILE_SUITE) == 0) {
        run_privprofile_checks(context);
    } else if (strcmp(name, K32_RESDATA_SUITE) == 0) {
        run_resdata_checks(context);
    } else if (strcmp(name, K32_MOVEFILEEX_SUITE) == 0) {
        run_movefileex_checks(context);
    } else if (strcmp(name, K32_FORMAT_MESSAGE_SUITE) == 0) {
        run_format_message_checks(context);
    } else if (strcmp(name, K32_LOCALTIME_SUITE) == 0) {
        run_localtime_checks(context);
    } else if (strcmp(name, K32_LOCALE_SUITE) == 0) {
        run_locale_checks(context);
    } else if (strcmp(name, K32_FILES_SUITE) == 0) {
        run_files_checks(context);
    } else if (strcmp(name, COMPONENT_VOLUME_SUITE) == 0) {
        run_volume_suite(context);
    } else if (strcmp(name, COMPONENT_VOLUME_DIES_SUITE) == 0) {
        run_volume_dies_suite(context);
    } else if (strcmp(name, COMPONENT_VOLUME_FULL_SUITE) == 0) {
        run_volume_full_suite(context);
    } else if (strcmp(name, COMPONENT_RESTART_SUITE) == 0) {
        run_component_restart_suite(context);
    } else if (strcmp(name, COMPONENT_WAVE_SUITE) == 0) {
        run_component_wave_suite(context);
    } else if (strcmp(name, COMPONENT_FM_SUITE) == 0) {
        run_component_fm_suite(context);
    } else if (strcmp(name, COMPONENT_FM_NONE_SUITE) == 0) {
        run_component_fm_none_suite(context);
    } else if (strcmp(name, COMPONENT_FM_RESTART_SUITE) == 0) {
        run_component_fm_restart_suite(context);
    } else if (strcmp(name, COMPONENT_NET_RESTART_SUITE) == 0) {
        run_component_net_restart_suite(context);
    } else if (strcmp(name, WINSOCK_LINK_SUITE) == 0) {
        run_winsock_link_suite(context);
    } else if (strcmp(name, WINSOCK_LINK_TOY_SUITE) == 0) {
        run_winsock_link_toy_suite(context);
    } else if (strcmp(name, WINSOCK_LINK_DIES_SUITE) == 0) {
        run_winsock_link_dies_suite(context);
    } else if (strcmp(name, WINSOCK_LINK_NONE_SUITE) == 0) {
        run_winsock_link_none_suite(context);
    } else if (strcmp(name, WINSOCK_SOCKETS_SUITE) == 0) {
        run_winsock_sockets_suite(context);
    } else if (strcmp(name, WINSOCK_SOCKETS_TOY_SUITE) == 0) {
        run_winsock_sockets_toy_suite(context);
    } else if (strcmp(name, WINSOCK_SOCKETS_DIES_SUITE) == 0) {
        run_winsock_sockets_dies_suite(context);
    } else if (strcmp(name, WINSOCK_SOCKETS_RESTART_SUITE) == 0) {
        run_winsock_sockets_restart_suite(context);
    } else if (strcmp(name, WINSOCK_FILES_SUITE) == 0) {
        run_winsock_files_suite(context);
    } else if (strcmp(name, WINSOCK_LOOPBACK_SUITE) == 0) {
        run_winsock_loopback_suite(context);
    } else if (strcmp(name, WINSOCK_THREAD_ENDS_SUITE) == 0) {
        run_winsock_ends_suite(context, false);
    } else if (strcmp(name, WINSOCK_SERVER_ENDS_SUITE) == 0) {
        run_winsock_ends_suite(context, true);
#ifdef CONFIG_GUI
    } else if (strcmp(name, GUI_SOCKET_MESSAGES_SUITE) == 0) {
        run_gui_socket_messages_suite(context);
    } else if (strcmp(name, GUI_NAME_MESSAGES_SUITE) == 0) {
        run_gui_name_messages_suite(context);
#endif
    } else if (strcmp(name, WINSOCK_WAIT_SUITE) == 0) {
        run_winsock_wait_suite(context);
    } else if (strcmp(name, WINSOCK_WAIT_RESTART_SUITE) == 0) {
        run_winsock_wait_restart_suite(context);
    } else if (strcmp(name, DSOUND_BUFFERS_SUITE) == 0) {
        run_dsound_buffers_suite(context);
    } else if (strcmp(name, DSOUND_BUFFERS_NONE_SUITE) == 0) {
        run_dsound_buffers_none_suite(context);
    } else if (strcmp(name, DSOUND_MIX_SUITE) == 0) {
        run_dsound_mix_suite(context);
#ifdef CONFIG_GUI
    } else if (strcmp(name, GUI_WINMM_WAVEOUT_SUITE) == 0) {
        run_winmm_waveout_suite(context);
    } else if (strcmp(name, GUI_WINMM_PLAYSOUND_SUITE) == 0) {
        run_winmm_playsound_suite(context);
    } else if (strcmp(name, GUI_WINMM_MIDI_SUITE) == 0) {
        run_winmm_midi_suite(context);
    } else if (strcmp(name, GUI_WINMM_TIME_SUITE) == 0) {
        run_winmm_time_suite(context);
    } else if (strcmp(name, GUI_MMTASK_SUITE) == 0) {
        run_mmtask_suite(context);
    } else if (strcmp(name, DDRAW_OBJECT_SUITE) == 0) {
        run_ddraw_object_suite(context);
    } else if (strcmp(name, DDRAW_DISPLAY_SUITE) == 0) {
        run_ddraw_display_suite(context);
    } else if (strcmp(name, DDRAW_SURFACE_SUITE) == 0) {
        run_ddraw_surface_suite(context);
    } else if (strcmp(name, DDRAW_BLIT_SUITE) == 0) {
        run_ddraw_blit_suite(context);
    } else if (strcmp(name, DDRAW_CHAIN_SUITE) == 0) {
        run_ddraw_chain_suite(context);
    } else if (strcmp(name, DDRAW_STUBS_SUITE) == 0) {
        run_ddraw_stubs_suite(context);
    } else if (strcmp(name, DSOUND_NONE_SUITE) == 0) {
        run_dsound_none_suite(context);
    } else if (strcmp(name, DSOUND_DEVICE_SUITE) == 0) {
        run_dsound_device_suite(context);
    } else if (strcmp(name, DSOUND_PLAY_SUITE) == 0) {
        run_dsound_play_suite(context);
    } else if (strcmp(name, DSOUND_STREAM_SUITE) == 0) {
        run_dsound_stream_suite(context);
    } else if (strcmp(name, DDRAW_VBLANK_SUITE) == 0) {
        run_ddraw_vblank_suite(context);
    } else if (strcmp(name, DDRAW_MODE_SUITE) == 0) {
        run_ddraw_mode_suite(context);
    } else if (strcmp(name, DDRAW_PALETTE_SUITE) == 0) {
        run_ddraw_palette_suite(context);
    } else if (strcmp(name, DDRAW_PRIMARY_SUITE) == 0) {
        run_ddraw_primary_suite(context);
    } else if (strcmp(name, DDRAW_CLIPPER_SUITE) == 0) {
        run_ddraw_clipper_suite(context);
    } else if (strcmp(name, DDRAW_DC_SUITE) == 0) {
        run_ddraw_dc_suite(context);
    } else if (strcmp(name, DDRAW_FLIP_SUITE) == 0) {
        run_ddraw_flip_suite(context);
    } else if (strcmp(name, DDRAW_FLIP_SHOWN_SUITE) == 0) {
        run_ddraw_flip_shown_suite(context);
    } else if (strcmp(name, DDRAW_FLIP_PACED_SUITE) == 0) {
        run_ddraw_flip_paced_suite(context);
    } else if (strcmp(name, DDRAW_GDI_SHOWN_SUITE) == 0) {
        run_ddraw_gdi_shown_suite(context);
    } else if (strcmp(name, DDRAW_LOST_SUITE) == 0) {
        run_ddraw_lost_suite(context);
    } else if (strcmp(name, DDRAW_GDI_SUITE) == 0) {
        run_ddraw_gdi_suite(context);
    } else if (strcmp(name, DDRAW_DEMO_SUITE) == 0) {
        run_ddraw_demo_suite(context);
    } else if (strcmp(name, GUI_PINBALL_CALLS_SUITE) == 0) {
        run_pinball_calls_suite(context);
    } else if (strcmp(name, GUI_DISPLAY_MODES_SUITE) == 0) {
        run_display_modes_suite(context);
    } else if (strcmp(name, GUI_DISPLAY_OWNERS_SUITE) == 0) {
        run_display_owners_suite(context);
    } else if (strcmp(name, GUI_ARRANGE_OWNERS_SUITE) == 0) {
        run_arrange_owners_suite(context);
    } else if (strcmp(name, GUI_OWNED_POPUPS_SUITE) == 0) {
        run_owned_popups_suite(context);
    } else if (strcmp(name, GUI_OWNER_CORNERS_SUITE) == 0) {
        run_owner_corners_suite(context);
    } else if (strcmp(name, GUI_SHOWN_PLACED_SUITE) == 0) {
        run_shown_placed_suite(context);
    } else if (strcmp(name, GUI_PLACED_GONE_SUITE) == 0) {
        run_placed_gone_suite(context);
    } else if (strcmp(name, GUI_BUTTON_LOOKS_SUITE) == 0) {
        run_button_looks_suite(context);
    } else if (strcmp(name, GUI_DRAW_SPEED_SUITE) == 0) {
        (void) run_draw_speed_suite(context);
    } else if (strcmp(name, GUI_DRAW_SENT_SUITE) == 0) {
        run_draw_sent_suite(context);
    } else if (strcmp(name, GUI_DRAW_SHOWN_WHOLE_SUITE) == 0) {
        run_draw_shown_whole_suite(context);
    } else if (strcmp(name, GUI_DISPLAY_SHELL_SUITE) == 0) {
        run_display_shell_suite(context);
    } else if (strcmp(name, GUI_DESK_PATTERN_SUITE) == 0) {
        run_desk_pattern_suite(context);
    } else if (strcmp(name, GUI_COMCTL32_SHEET_SUITE) == 0) {
        run_comctl32_sheet_suite(context);
    } else if (strcmp(name, GUI_DISPLAY_PROPERTIES_SUITE) == 0) {
        run_display_properties_suite(context);
    } else if (strcmp(name, GUI_CONTROL_PANEL_SUITE) == 0) {
        run_control_panel_suite(context);
#endif
    } else if (strcmp(name, FS_MOUNT_SUITE) == 0) {
        run_fs_mount_suite(context, 2);
    } else if (strcmp(name, K32_MAPPING_FILE_SUITE) == 0) {
        run_mapping_file_suite(context);
    } else if (strcmp(name, K32_FOREIGN_LIBRARY_SUITE) == 0) {
        run_foreign_library_suite(context);
    } else if (strcmp(name, K32_FOREIGN_DRIVE_SUITE) == 0) {
        run_foreign_drive_suite(context);
    } else if (strcmp(name, K32_DOS_CONSOLE_PARENT_SUITE) == 0) {
        run_dos_console_parent_suite(context);
    } else if (strcmp(name, K32_DOS_SCREEN_PARENT_SUITE) == 0) {
        run_dos_screen_parent_suite(context);
    } else if (strcmp(name, K32_CONSOLE_RAW_SUITE) == 0) {
        run_console_raw_suite(context);
    } else if (strcmp(name, K32_DOS_KEYS_SUITE) == 0) {
        run_dos_keys_suite(context);
    } else if (strcmp(name, K32_DOS_CHARS_SUITE) == 0) {
        run_dos_chars_suite(context);
    } else if (strcmp(name, K32_DOS_TEMPLATE_SUITE) == 0) {
        run_dos_template_suite(context);
    } else if (strcmp(name, K32_DOS_RUN_SUITE) == 0) {
        run_dos_run_suite(context, false);
    } else if (strcmp(name, K32_DOS_RUN_CD_SUITE) == 0) {
        run_dos_run_suite(context, true);
    } else if (strcmp(name, K32_DOS_KNOWN_SUITE) == 0) {
        run_dos_known_suite(context);
    } else if (strcmp(name, K32_DOS_COMMAND_SUITE) == 0) {
        run_dos_command_suite(context);
    } else if (strcmp(name, K32_DOS_PIF_SUITE) == 0) {
        run_dos_pif_suite(context);
    } else if (strcmp(name, K32_DOS_LISTED_SUITE) == 0) {
        run_dos_listed_suite(context);
    } else if (strcmp(name, K32_DOS_ENDINGS_SUITE) == 0) {
        run_dos_endings_suite(context);
    } else if (strcmp(name, K32_DOS_SESSION_SUITE) == 0) {
        run_dos_session_suite(context);
    } else if (strcmp(name, K32_DOS_FILES_SUITE) == 0) {
        run_dos_files_suite(context);
    } else if (strcmp(name, K32_DOS_DIRS_SUITE) == 0) {
        run_dos_dirs_suite(context);
    } else if (strcmp(name, K32_FOREIGN_NO_HOST_SUITE) == 0) {
        run_foreign_no_host_suite(context);
    } else if (strcmp(name, K32_FOREIGN_CATALOG_SUITE) == 0) {
        run_foreign_catalog_suite(context);
    } else if (strcmp(name, PROCESS_LDT_SUITE) == 0) {
        run_process_ldt_suite(context);
    } else if (strcmp(name, PROCESS_LDT_FAULT_SUITE) == 0) {
        run_process_ldt_fault_suite(context);
    } else if (strcmp(name, VM86_LOW_MEMORY_SUITE) == 0) {
        run_vm86_low_memory_suite(context);
    } else if (strcmp(name, VM86_RUN_SUITE) == 0) {
        run_vm86_run_suite(context);
    } else if (strcmp(name, VM86_FLAGS_SUITE) == 0) {
        run_vm86_flags_suite(context);
    } else if (strcmp(name, VM86_STOPPED_SUITE) == 0) {
        run_vm86_stopped_suite(context);
    } else if (strcmp(name, VM86_PROTECTED_SUITE) == 0) {
        run_vm86_protected_suite(context);
    } else if (strcmp(name, VM86_VIDEO_SUITE) == 0) {
        run_vm86_video_suite(context);
    } else if (strcmp(name, GUI_FOREIGN_NE_SUITE) == 0) {
        run_foreign_ne_suite(context);
#ifdef CONFIG_GUI
    } else if (strcmp(name, GUI_W16_RUN_SUITE) == 0) {
        run_w16_run_suite(context, false);
    } else if (strcmp(name, GUI_W16_RUN_CD_SUITE) == 0) {
        run_w16_run_suite(context, true);
    } else if (strcmp(name, GUI_W16_WATCH_SUITE) == 0) {
        run_w16_watch_suite(context);
    } else if (strcmp(name, GUI_W16_EXTRACT_ICON_SUITE) == 0) {
        run_w16_extract_icon_suite(context);
    } else if (strcmp(name, GUI_W16_MENU_EDGE_SUITE) == 0) {
        run_w16_menu_edge_suite(context);
    } else if (strcmp(name, GUI_W16_GAME_SUITE) == 0) {
        run_w16_game_suite(context);
    } else if (strcmp(name, GUI_WRITE_README_SUITE) == 0) {
        run_write_readme_suite(context);
    } else if (strcmp(name, GUI_ACROBAT_SETUP_SUITE) == 0) {
        run_acrobat_setup_suite(context);
    } else if (strcmp(name, GUI_W16_ISDEL_SUITE) == 0) {
        run_w16_isdel_suite(context);
#endif
    } else if (strcmp(name, K32_DISK_PROGRAMS_SUITE) == 0) {
        run_disk_programs_suite(context);
    } else if (strcmp(name, FS_IDE_FALLBACK_SUITE) == 0) {
        /* The IDE disk's list: the ATA component, the RAM disk and the FAT server. */
        run_fs_mount_suite(context, 3);
    } else if (strcmp(name, FS_UNMOUNTED_SUITE) == 0) {
        run_fs_unmounted_suite(context);
    } else if (strcmp(name, FS_CD_SUITE) == 0) {
        run_fs_cd_suite(context);
    } else if (strcmp(name, FS_CD_EMPTY_SUITE) == 0) {
        run_fs_cd_empty_suite(context);
    } else if (strcmp(name, FS_CD_CHANGE_SUITE) == 0) {
        run_fs_cd_change_suite(context);
#ifdef CONFIG_GUI
    } else if (strcmp(name, GUI_CD_DRIVE_SUITE) == 0) {
        run_gui_cd_drive_suite(context);
#endif
    } else if (strcmp(name, FS_REMOUNT_SUITE) == 0) {
        run_fs_remount_suite(context);
    } else if (strcmp(name, VWIN32_READ_SUITE) == 0) {
        run_vwin32_read_suite(context);
    } else if (strcmp(name, VWIN32_WRITE_SUITE) == 0) {
        run_vwin32_write_suite(context);
    } else if (strcmp(name, VWIN32_DISK_SUITE) == 0) {
        run_vwin32_disk_suite(context);
    } else if (strcmp(name, K32_PROFILE_BLANK_SUITE) == 0) {
        run_profile_blank_suite(context);
    } else if (strcmp(name, FS_PROFILE_SUITE) == 0) {
        run_fs_profile_suite(context);
    } else if (strcmp(name, FS_PROFILE_KILLED_SUITE) == 0) {
        run_fs_profile_killed_suite(context);
    } else if (strcmp(name, FS_FILES_SUITE) == 0) {
        run_fs_files_suite(context, 2);
    } else if (strcmp(name, FS_OPENS_SUITE) == 0) {
        run_fs_opens_suite(context);
    } else if (strcmp(name, FS_D_SUITE) == 0) {
        run_fs_d_suite(context);
    } else if (strcmp(name, FS_IDE_SUITE) == 0) {
        run_fs_files_suite(context, 3);
    } else if (strcmp(name, FS_DIRS_SUITE) == 0) {
        run_fs_dirs_suite(context);
    } else if (strcmp(name, FS_FIND_SUITE) == 0) {
        run_fs_find_suite(context);
    } else if (strcmp(name, FS_TIMES_SUITE) == 0) {
        run_fs_times_suite(context);
    } else if (strcmp(name, K32_SYSCALL_SUITE) == 0) {
        run_syscall_checks(context);
    } else if (strcmp(name, PE_RELOC_SUITE) == 0) {
        run_reloc_checks(context);
    } else if (strcmp(name, PE_DLL_IMPORTS_SUITE) == 0) {
        run_dll_import_checks(context);
    } else if (strcmp(name, PE_DLL_ATTACH_SUITE) == 0) {
        run_dll_attach_checks(context);
    } else if (strcmp(name, K32_MODULES_SUITE) == 0) {
        run_modules_checks(context);
    } else if (strcmp(name, K32_LOAD_LIBRARY_SUITE) == 0) {
        run_load_library_checks(context);
    } else if (strcmp(name, DLL_VC2_IMPLICIT_SUITE) == 0) {
        run_vc2_dll_checks(context, vc2_implicit_imports, IMPORTS_LEN(vc2_implicit_imports), NULL);
    } else if (strcmp(name, DLL_VC2_DATA_SUITE) == 0) {
        run_vc2_dll_checks(context, vc2_data_imports, IMPORTS_LEN(vc2_data_imports), NULL);
    } else if (strcmp(name, DLL_VC2_EXPLICIT_SUITE) == 0 ||
               strcmp(name, DLL_VC2_ATTACH_SUITE) == 0) {
        run_vc2_explicit_checks(context);
    } else if (strcmp(name, DLL_VC2_RELOCATED_SUITE) == 0) {
        run_vc2_dll_checks(context, vc2_relocated_imports, IMPORTS_LEN(vc2_relocated_imports),
                           second_dll_relocated);
    } else if (strcmp(name, CRT_VC2_EMPTY_MAIN_SUITE) == 0) {
        run_crt_empty_main_checks(context);
    } else if (strcmp(name, CRT_VC2_HELLO_SUITE) == 0) {
        run_crt_hello_checks(context);
    } else if (strcmp(name, W95T_RUN_SUITE) == 0) {
        run_w95t_checks(context, false);
    } else if (strcmp(name, W95T_RUN_PAGE_ZERO_SUITE) == 0) {
        run_w95t_checks(context, true);
    } else if (strcmp(name, PROCESS_REPEAT_SUITE) == 0) {
        run_repeat_checks(context);
    }
#ifdef CONFIG_GUI
    else if (strcmp(name, GUI_KEYBD_WAKE_SUITE) == 0) {
        run_gui_keybd_wake_checks(context);
    } else if (strcmp(name, GUI_WORK_AREA_SUITE) == 0) {
        run_gui_work_area_checks(context);
    } else if (strcmp(name, GUI_TOPMOST_SUITE) == 0) {
        run_gui_topmost_checks(context);
    } else if (strcmp(name, GUI_MINIMIZE_SUITE) == 0) {
        run_gui_minimize_checks(context);
    } else if (strcmp(name, GUI_VM_PM16_SUITE) == 0) {
        run_gui_vm_pm16_checks(context);
    } else if (strcmp(name, GUI_EXTRACT_ICON_SUITE) == 0) {
        run_gui_extract_icon_checks(context);
    } else if (strcmp(name, DLL_SYSTEM_ORDINALS_SUITE) == 0) {
        run_system_ordinals_checks(context);
    } else if (strcmp(name, USER_SEND_THREADS_SUITE) == 0) {
        run_send_threads_checks(context);
    } else if (strcmp(name, USER_THREAD_QUEUES_SUITE) == 0) {
        run_thread_queues_checks(context);
    } else if (strcmp(name, USER_MSGWAIT_SEND_SUITE) == 0) {
        run_msgwait_send_checks(context);
    } else if (strcmp(name, USER_BROADCAST_SUITE) == 0) {
        run_broadcast_checks(context);
    } else if (strcmp(name, GUI_FIND_WINDOW_EX_SUITE) == 0) {
        run_find_window_ex_checks(context);
    } else if (strcmp(name, GUI_DEFAULT_PLACE_SUITE) == 0) {
        run_default_place_checks(context);
    } else if (strcmp(name, GUI_OWN_FRAME_SUITE) == 0) {
        run_own_frame_checks(context);
    } else if (strcmp(name, GUI_SAVED_BITS_STALE_SUITE) == 0) {
        run_saved_bits_stale_checks(context);
    } else if (strcmp(name, GUI_SAVED_BITS_CONTROLS_SUITE) == 0) {
        run_gui_status_checks(context, gui_saved_bits_controls_checks,
                              GUI_SAVED_BITS_CONTROLS_CHECKS_LEN);
    } else if (strcmp(name, GUI_SHELL_FOLDERS_SUITE) == 0) {
        run_shell_folders_checks(context);
    } else if (strcmp(name, GUI_FILE_BOX_SUITE) == 0) {
        run_file_box_checks(context);
    } else if (strcmp(name, SHELL_BIN_VERBS_SUITE) == 0) {
        run_bin_verbs_checks(context);
    } else if (strcmp(name, SHELL_COPY_SELF_SUITE) == 0) {
        run_copy_self_checks(context);
    } else if (strcmp(name, SHELL_APP_PATHS_SUITE) == 0) {
        run_app_paths_checks(context);
    } else if (strcmp(name, GUI_FULL_SCREEN_SUITE) == 0) {
        run_full_screen_checks(context);
    } else if (strcmp(name, SHELL_LINK_ICON_SUITE) == 0) {
        run_link_icon_checks(context);
    } else if (strcmp(name, GUI_FOLDER_OPEN_SUITE) == 0) {
        run_folder_open_checks(context);
    } else if (strcmp(name, GUI_FOLDER_VIEWS_SUITE) == 0) {
        run_folder_views_checks(context);
    } else if (strcmp(name, GUI_FOLDER_STREAMS_SUITE) == 0) {
        run_folder_streams_checks(context);
    } else if (strcmp(name, GUI_FOLDER_BARS_SUITE) == 0) {
        run_folder_bars_checks(context);
    } else if (strcmp(name, GUI_FOLDER_FILES_SUITE) == 0) {
        run_folder_files_checks(context);
    } else if (strcmp(name, GUI_FOLDER_REFRESH_SUITE) == 0) {
        run_folder_refresh_checks(context);
    } else if (strcmp(name, GUI_RECYCLE_WINDOW_SUITE) == 0) {
        run_recycle_window_checks(context);
    } else if (strcmp(name, GUI_PROGMAN_SUITE) == 0) {
        run_progman_checks(context);
    } else if (strcmp(name, GUI_CLOSE_WINDOW_SUITE) == 0) {
        run_close_window_checks(context);
    } else if (strcmp(name, GUI_ACTIVATION_SUITE) == 0) {
        run_activation_checks(context);
    } else if (strcmp(name, GUI_SHELL_HOOK_SUITE) == 0) {
        run_shell_hook_checks(context);
    } else if (strcmp(name, USER_COPYDATA_SUITE) == 0) {
        run_copydata_checks(context);
    } else if (strcmp(name, USER_W95STUBS_SUITE) == 0) {
        run_user_w95stubs_checks(context);
    } else if (strcmp(name, GUI_PALETTE_USE_SUITE) == 0) {
        run_palette_use_checks(context);
    } else if (strcmp(name, GUI_ICON_FILES_SUITE) == 0) {
        run_icon_files_checks(context);
    } else if (strcmp(name, GUI_CURSOR_GONE_SUITE) == 0) {
        run_cursor_gone_checks(context);
    } else if (strcmp(name, GUI_EXCLUSIVE_SCREEN_SUITE) == 0) {
        run_exclusive_screen_checks(context);
    } else if (strcmp(name, GUI_EXCLUSIVE_BOX_SUITE) == 0) {
        run_exclusive_box_checks(context);
    } else if (strcmp(name, GUI_EXCLUSIVE_INDEX_SUITE) == 0) {
        run_exclusive_index_checks(context, "exclusive_index");
    } else if (strcmp(name, GUI_EXCLUSIVE_RECOLOUR_SUITE) == 0) {
        run_exclusive_index_checks(context, "exclusive_recolour");
    } else if (strcmp(name, GUI_EXCLUSIVE_CHILD_SUITE) == 0) {
        run_exclusive_index_checks(context, "exclusive_child");
    } else if (strcmp(name, GUI_EXCLUSIVE_OWN_SUITE) == 0) {
        run_exclusive_index_checks(context, "exclusive_own");
    } else if (strcmp(name, GUI_EXCLUSIVE_BOX_GONE_SUITE) == 0) {
        run_exclusive_box_gone_checks(context);
    } else if (strcmp(name, GUI_EXCLUSIVE_WINDOWS_SUITE) == 0) {
        run_exclusive_windows_checks(context);
    } else if (strcmp(name, GUI_EXCLUSIVE_NESTED_SUITE) == 0) {
        run_exclusive_nested_checks(context);
    } else if (strcmp(name, GUI_EXCLUSIVE_END_SUITE) == 0) {
        run_exclusive_end_checks(context);
    } else if (strcmp(name, GUI_EXCLUSIVE_CRASH_SUITE) == 0) {
        run_exclusive_crash_checks(context);
    } else if (strcmp(name, GUI_SUSPEND_SEND_SUITE) == 0) {
        run_suspend_send_checks(context);
    } else if (strcmp(name, GUI_CARRY_STRINGS_SUITE) == 0) {
        run_carry_strings_checks(context);
    } else if (strcmp(name, USER_WINDOW_TEXT_SUITE) == 0) {
        run_gui_status_checks(context, user_window_text_checks, USER_WINDOW_TEXT_CHECKS_LEN);
    } else if (strcmp(name, USER_DIALOG_LONG_TEXT_SUITE) == 0) {
        run_gui_status_checks(context, user_dialog_long_text_checks,
                              USER_DIALOG_LONG_TEXT_CHECKS_LEN);
    } else if (strcmp(name, GUI_DDE_CARRY_SUITE) == 0) {
        run_dde_carry_checks(context);
    } else if (strcmp(name, GUI_METAFILE_PLAY_SUITE) == 0) {
        run_metafile_play_checks(context);
    } else if (strcmp(name, GUI_DDE_PAIR_SUITE) == 0) {
        run_dde_pair_checks(context);
    } else if (strcmp(name, GUI_VIEWS_SCROLL_SUITE) == 0) {
        run_views_scroll_checks(context);
    } else if (strcmp(name, GUI_VIEWS_MODES_SUITE) == 0) {
        run_views_modes_checks(context);
    } else if (strcmp(name, GUI_VIEWS_HEADER_SUITE) == 0) {
        run_views_header_checks(context);
    } else if (strcmp(name, GUI_VIEWS_DETAILS_SUITE) == 0) {
        run_views_details_checks(context);
    } else if (strcmp(name, GUI_VIEWS_LABEL_SUITE) == 0) {
        run_views_label_checks(context);
    } else if (strcmp(name, GUI_VIEWS_SELECT_SUITE) == 0) {
        run_views_select_checks(context);
    } else if (strcmp(name, GUI_VIEWS_ARRANGE_SUITE) == 0) {
        run_views_arrange_checks(context);
    } else if (strcmp(name, GUI_VIEWS_THREADS_SUITE) == 0) {
        run_views_threads_checks(context);
    } else if (strcmp(name, GUI_VIEWS_STATUS_SUITE) == 0) {
        run_views_status_checks(context);
    } else if (strcmp(name, GUI_VIEWS_STATUS_SIZED_SUITE) == 0) {
        run_views_status_sized_checks(context);
    } else if (strcmp(name, GUI_VIEWS_CURSOR_SUITE) == 0) {
        run_views_cursor_checks(context);
    } else if (strcmp(name, GUI_VIEWS_TOOLBAR_SUITE) == 0) {
        run_views_toolbar_checks(context);
    } else if (strcmp(name, GUI_VIEWS_TABS_SUITE) == 0) {
        run_views_tabs_checks(context);
    } else if (strcmp(name, GUI_VIEWS_ACROSS_SUITE) == 0) {
        run_views_across_checks(context);
    } else if (strcmp(name, GUI_VIEWS_WHEEL_SUITE) == 0) {
        run_views_wheel_checks(context);
    } else if (strcmp(name, GUI_DESKTOP_FILES_SUITE) == 0) {
        run_desktop_files_checks(context);
    } else if (strcmp(name, GUI_TRAY_PROTOCOL_SUITE) == 0) {
        run_tray_protocol_checks(context);
    } else if (strcmp(name, GUI_MIN_RECT_SUITE) == 0) {
        run_min_rect_checks(context);
    } else if (strcmp(name, GUI_SWITCH_KEYS_SUITE) == 0) {
        run_switch_keys_checks(context);
    } else if (strcmp(name, GUI_WINDOWS_KEY_SUITE) == 0) {
        run_windows_key_checks(context);
    } else if (strcmp(name, GUI_WINDOWS_KEY_EXCLUSIVE_SUITE) == 0) {
        run_windows_key_exclusive_checks(context);
    } else if (strcmp(name, GUI_INPUT_IDLE_SUITE) == 0) {
        run_input_idle_checks(context);
    } else if (strcmp(name, GUI_BUTTON_PICTURE_SUITE) == 0) {
        run_button_picture_checks(context);
    } else if (strcmp(name, GUI_TASK_MENU_SUITE) == 0) {
        run_task_menu_checks(context);
    } else if (strcmp(name, GUI_DESKTOP_SUITE) == 0) {
        run_desktop_checks(context);
    } else if (strcmp(name, GUI_ARRANGE_SUITE) == 0) {
        run_arrange_checks(context);
    } else if (strcmp(name, SHELL_UNNAMED_SUITE) == 0) {
        run_unnamed_checks(context);
    } else if (strcmp(name, SHELL_RUN_BOX_SUITE) == 0) {
        run_run_box_checks(context);
    } else if (strcmp(name, SHELL_EXIT_BOX_SUITE) == 0) {
        run_exit_box_checks(context);
    } else if (strcmp(name, GUI_ANIMATED_RECTS_SUITE) == 0) {
        run_animated_rects_checks(context);
    } else if (strcmp(name, GUI_CUT_BRUSH_SUITE) == 0) {
        run_cut_brush_checks(context);
    } else if (strcmp(name, GUI_PALETTE_TOOLS_SUITE) == 0) {
        run_palette_tools_checks(context);
    } else if (strcmp(name, GUI_TASKMAN_SUITE) == 0) {
        run_taskman_checks(context);
    } else if (strcmp(name, USER_END_SESSION_SUITE) == 0) {
        run_end_session_checks(context);
    } else if (strcmp(name, GUI_REGEDIT_SUITE) == 0) {
        run_gui_regedit_checks(context);
    } else if (strcmp(name, GUI_MSPAINT_TOOLS_SUITE) == 0) {
        run_gui_mspaint_tools_checks(context);
    } else if (strcmp(name, GUI_MSPAINT_FILES_SUITE) == 0) {
        run_gui_mspaint_files_checks(context);
    } else if (strcmp(name, GUI_MSPAINT_EDIT_SUITE) == 0) {
        run_gui_mspaint_edit_checks(context);
    } else if (strcmp(name, GUI_MSPAINT_FORMATS_SUITE) == 0) {
        run_gui_mspaint_formats_checks(context);
    } else if (strcmp(name, GUI_MSPAINT_VIEW_SUITE) == 0) {
        run_gui_mspaint_view_checks(context);
    } else if (strcmp(name, GUI_MSPAINT_SPRAY_SUITE) == 0) {
        run_gui_mspaint_spray_checks(context);
    } else if (strcmp(name, GUI_MSPAINT_TEXT_SUITE) == 0) {
        run_gui_mspaint_text_checks(context);
    } else if (strcmp(name, GUI_MSPAINT_SHAPES_SUITE) == 0) {
        run_gui_mspaint_shapes_checks(context);
    } else if (strcmp(name, GUI_MSPAINT_SELECT_SUITE) == 0) {
        run_gui_mspaint_select_checks(context);
    } else if (strcmp(name, GUI_MSPAINT_IMAGE_SUITE) == 0) {
        run_gui_mspaint_image_checks(context);
    } else if (strcmp(name, GUI_MSPAINT_BOXES_SUITE) == 0) {
        run_gui_mspaint_boxes_checks(context);
    } else if (strcmp(name, GUI_MSPAINT_BIG_SUITE) == 0) {
        run_gui_mspaint_big_checks(context);
    } else if (strcmp(name, GUI_MSPAINT_WALLPAPER_SUITE) == 0) {
        run_gui_mspaint_wallpaper_checks(context);
    } else if (strcmp(name, GUI_DESTROY_FAMILY_SUITE) == 0) {
        run_gui_destroy_family_checks(context);
    } else if (strcmp(name, GUI_PLACEMENT_SUITE) == 0) {
        run_gui_placement_checks(context);
    } else if (strcmp(name, GUI_DIB_RLE_SUITE) == 0) {
        run_gui_dib_rle_checks(context);
    } else if (strcmp(name, GUI_END_DIALOG_OWNER_SUITE) == 0) {
        run_gui_end_dialog_owner_checks(context);
    } else if (strcmp(name, GUI_WORDPAD_START_SUITE) == 0) {
        run_gui_wordpad_start_checks(context);
    } else if (strcmp(name, GUI_WORDPAD_FILES_SUITE) == 0) {
        run_gui_wordpad_files_checks(context);
    } else if (strcmp(name, GUI_WORDPAD_INSERT_SUITE) == 0) {
        run_gui_wordpad_insert_checks(context);
    } else if (strcmp(name, GUI_WORDPAD_FORMAT_SUITE) == 0) {
        run_gui_wordpad_format_checks(context);
    } else if (strcmp(name, GUI_WORDPAD_EDIT_SUITE) == 0) {
        run_gui_wordpad_edit_checks(context);
    } else if (strcmp(name, GUI_WORDPAD_DRAG_SUITE) == 0) {
        run_gui_wordpad_drag_checks(context);
    } else if (strcmp(name, GUI_WORDPAD_PASTE_SUITE) == 0) {
        run_gui_wordpad_paste_checks(context);
    } else if (strcmp(name, GUI_WORDPAD_BOXES_SUITE) == 0) {
        run_gui_wordpad_boxes_checks(context);
    } else if (strcmp(name, GUI_WORDPAD_FONTS_SUITE) == 0) {
        run_gui_wordpad_fonts_checks(context);
    } else if (strcmp(name, GUI_MSPAINT_START_SUITE) == 0) {
        run_gui_mspaint_start_checks(context);
    } else if (strcmp(name, GUI_SHELL_EXECUTE_SUITE) == 0) {
        run_gui_shell_execute_checks(context);
    } else if (strcmp(name, GUI_FOLDER_KEYS_SUITE) == 0) {
        run_folder_keys_checks(context);
    } else if (strcmp(name, GUI_TASKBAR_SUITE) == 0) {
        run_gui_taskbar_checks(context);
    } else if (strcmp(name, GUI_TRAY_ICONS_SUITE) == 0) {
        run_gui_tray_icons_checks(context);
    } else if (strcmp(name, CONSOLE_VIEW_SUITE) == 0) {
        run_console_view_checks(context);
    } else if (strcmp(name, CONSOLE_ORIGIN_WINDOW_SUITE) == 0) {
        run_console_origin_window_checks(context);
    } else if (strcmp(name, CONSOLE_CHILD_SHOWN_SUITE) == 0) {
        run_console_child_shown_checks(context);
    } else if (strcmp(name, CONSOLE_CLOSE_SUITE) == 0) {
        run_console_close_checks(context);
    } else if (strcmp(name, CONSOLE_REDRAW_SUITE) == 0) {
        run_console_redraw_checks(context);
    } else if (strcmp(name, GUI_DOS_FINISHED_SUITE) == 0) {
        run_dos_finished_suite(context);
    } else if (strcmp(name, GUI_DOS_CASCADE_SUITE) == 0) {
        run_dos_cascade_suite(context);
    } else if (strcmp(name, GUI_DOS_ROWS_SUITE) == 0) {
        run_dos_rows_suite(context);
    } else if (strcmp(name, GUI_DOS_VIEW_SUITE) == 0) {
        run_dos_view_suite(context);
    } else if (strcmp(name, GUI_DOS_VIEW_LARGE_SUITE) == 0) {
        run_dos_view_large_suite(context);
    } else if (strcmp(name, GUI_DOS_VIEW_PLANES_SUITE) == 0) {
        run_dos_view_planes_suite(context);
    } else if (strcmp(name, GUI_DOS_LETTERS_SUITE) == 0) {
        run_dos_letters_suite(context);
    } else if (strcmp(name, GUI_DOS_WINDOW_SUITE) == 0) {
        run_dos_window_suite(context);
    } else if (strcmp(name, GUI_DOS_WINDOW_WORDS_SUITE) == 0) {
        run_dos_window_words_suite(context);
    } else if (strcmp(name, GUI_DOS_KNOWN_SUITE) == 0) {
        run_dos_known_window_suite(context);
    } else if (strcmp(name, GUI_DOS_ENDINGS_SUITE) == 0) {
        run_dos_endings_window_suite(context);
    } else if (strcmp(name, GUI_DOS_REDIRECT_SUITE) == 0) {
        run_dos_redirect_suite(context);
    } else if (strcmp(name, GUI_DOS_CLOSE_AWARE_SUITE) == 0) {
        run_dos_close_aware_suite(context);
    } else if (strcmp(name, GUI_DOS_CLOSING_SUITE) == 0) {
        run_dos_closing_suite(context);
    } else if (strcmp(name, GUI_DOS_CHILD_TITLE_SUITE) == 0) {
        run_dos_child_title_suite(context);
    } else if (strcmp(name, GUI_DOS_BAT_WINDOW_SUITE) == 0) {
        run_dos_bat_window_suite(context);
    } else if (strcmp(name, GUI_DOS_BAT_SHELL_SUITE) == 0) {
        run_dos_bat_shell_suite(context);
    } else if (strcmp(name, GUI_DOS_REFUSED_CLOSE_SUITE) == 0) {
        run_dos_refused_close_suite(context);
    } else if (strcmp(name, GUI_DOS_TERMINATED_SUITE) == 0) {
        run_dos_terminated_suite(context);
    } else if (strcmp(name, GUI_DOS_PIF_SUITE) == 0) {
        run_dos_pif_window_suite(context);
    } else if (strcmp(name, GUI_DOS_CLOSED_ACTIVE_SUITE) == 0) {
        run_dos_closed_active_suite(context);
    } else if (strcmp(name, GUI_DOS_EDIT_KNOWN_SUITE) == 0) {
        run_dos_edit_known_suite(context);
    } else if (strcmp(name, CONSOLE_WINDOW_SUITE) == 0) {
        run_console_window_checks(context);
    } else if (strcmp(name, CONSOLE_FONTS_SUITE) == 0) {
        run_console_fonts_checks(context);
    } else if (strcmp(name, CONSOLE_AUTO_SUITE) == 0) {
        run_console_auto_checks(context);
    } else if (strcmp(name, CONSOLE_GLYPHS_SUITE) == 0) {
        run_console_glyphs_checks(context, false);
    } else if (strcmp(name, CONSOLE_GLYPHS_SCREENDUMP_SUITE) == 0) {
        run_console_glyphs_checks(context, true);
    } else if (strcmp(name, CONSOLE_KEYS_SUITE) == 0) {
        run_console_keys_checks(context, console_keys_checks,
                                sizeof(console_keys_checks) / sizeof(console_keys_checks[0]));
    } else if (strcmp(name, CONSOLE_MENU_SUITE) == 0) {
        run_console_menu_checks(context, false);
    } else if (strcmp(name, CONSOLE_MENU_SCREENDUMP_SUITE) == 0) {
        run_console_menu_checks(context, true);
    } else if (strcmp(name, CONSOLE_MENU_ENDED_SUITE) == 0) {
        run_console_menu_ended_checks(context);
    } else if (strcmp(name, CONSOLE_TYPED_SUITE) == 0) {
        run_console_typed_checks(context, false);
    } else if (strcmp(name, CONSOLE_TYPED_SCREENDUMP_SUITE) == 0) {
        run_console_typed_checks(context, true);
    } else if (strcmp(name, CONSOLE_KEYS_CTRL_SUITE) == 0) {
        run_console_keys_checks(context, console_keys_ctrl_checks,
                                sizeof(console_keys_ctrl_checks) /
                                    sizeof(console_keys_ctrl_checks[0]));
    } else if (strcmp(name, GUI_CLASS_PROBE_SUITE) == 0) {
        run_gui_class_probe_checks(context);
    } else if (strcmp(name, GUI_CREATE_SUITE) == 0) {
        run_gui_status_checks(context, gui_create_checks, GUI_CREATE_CHECKS_LEN);
    } else if (strcmp(name, GUI_CLASS_MODULE_SUITE) == 0) {
        run_gui_status_checks(context, gui_class_module_checks, GUI_CLASS_MODULE_CHECKS_LEN);
    } else if (strcmp(name, GUI_MESSAGES_SUITE) == 0) {
        run_gui_status_checks(context, gui_message_checks, GUI_MESSAGE_CHECKS_LEN);
    } else if (strcmp(name, GUI_EDGES_SUITE) == 0) {
        run_gui_status_checks(context, gui_edge_checks, GUI_EDGE_CHECKS_LEN);
    } else if (strcmp(name, GUI_QUERIES_SUITE) == 0) {
        run_gui_status_checks(context, gui_query_checks, GUI_QUERY_CHECKS_LEN);
    } else if (strcmp(name, GUI_CLIPBOARD_SUITE) == 0) {
        run_gui_clipboard_checks(context);
    } else if (strcmp(name, GUI_CLIP_FORMATS_SUITE) == 0) {
        run_gui_clip_formats_checks(context);
    } else if (strcmp(name, OLE_CLIPBOARD_SUITE) == 0) {
        run_ole_clipboard_checks(context);
    } else if (strcmp(name, GUI_CONTROLS_SUITE) == 0) {
        run_gui_controls_checks(context);
    } else if (strcmp(name, GUI_SCROLL_API_SUITE) == 0) {
        run_gui_status_checks(context, gui_scroll_api_checks, GUI_SCROLL_API_CHECKS_LEN);
    } else if (strcmp(name, GUI_ABOUT_SUITE) == 0) {
        run_gui_status_checks(context, gui_about_checks, GUI_ABOUT_CHECKS_LEN);
    } else if (strcmp(name, GUI_STRINGS_SUITE) == 0) {
        run_gui_status_checks(context, gui_string_checks, GUI_STRING_CHECKS_LEN);
    } else if (strcmp(name, GUI_WINDOWS_SUITE) == 0) {
        run_gui_status_checks(context, gui_window_checks, GUI_WINDOW_CHECKS_LEN);
    } else if (strcmp(name, GUI_DIALOG_KEYS_SUITE) == 0) {
        run_gui_status_checks(context, gui_dialog_key_checks, GUI_DIALOG_KEY_CHECKS_LEN);
    } else if (strcmp(name, GUI_RIGHT_CLICK_SUITE) == 0) {
        run_gui_status_checks(context, gui_right_click_checks, GUI_RIGHT_CLICK_CHECKS_LEN);
    } else if (strcmp(name, GUI_SYSTEM_MENU_SUITE) == 0) {
        run_gui_status_checks(context, gui_system_menu_checks, GUI_SYSTEM_MENU_CHECKS_LEN);
    } else if (strcmp(name, GUI_GDI_PRINT_SUITE) == 0) {
        run_gui_status_checks(context, gui_gdi_print_checks, GUI_GDI_PRINT_CHECKS_LEN);
    } else if (strcmp(name, GUI_BITMAPS_SUITE) == 0) {
        run_gui_status_checks(context, gui_bitmap_checks, GUI_BITMAP_CHECKS_LEN);
    } else if (strcmp(name, GUI_REGIONS_SUITE) == 0) {
        run_gui_status_checks(context, gui_region_checks, GUI_REGION_CHECKS_LEN);
    } else if (strcmp(name, GUI_DC_STATE_SUITE) == 0) {
        run_gui_status_checks(context, gui_dc_state_checks, GUI_DC_STATE_CHECKS_LEN);
    } else if (strcmp(name, GUI_CLIP_SUITE) == 0) {
        run_gui_status_checks(context, gui_clip_checks, GUI_CLIP_CHECKS_LEN);
    } else if (strcmp(name, GUI_OWED_MEANWHILE_SUITE) == 0) {
        run_gui_status_checks(context, gui_owed_meanwhile_checks, GUI_OWED_MEANWHILE_CHECKS_LEN);
    } else if (strcmp(name, GUI_EARLY_ERASE_SUITE) == 0) {
        run_gui_status_checks(context, gui_early_erase_checks, GUI_EARLY_ERASE_CHECKS_LEN);
    } else if (strcmp(name, GUI_UPDATE_SUITE) == 0) {
        run_gui_status_checks(context, gui_update_checks, GUI_UPDATE_CHECKS_LEN);
    } else if (strcmp(name, GUI_FONTS_SUITE) == 0) {
        run_gui_status_checks(context, gui_font_checks, GUI_FONT_CHECKS_LEN);
    } else if (strcmp(name, GUI_TEXT_LONG_SUITE) == 0) {
        run_gui_status_checks(context, gui_text_long_checks, GUI_TEXT_LONG_CHECKS_LEN);
    } else if (strcmp(name, GUI_GAMEGDI_SUITE) == 0) {
        run_gui_status_checks(context, gui_gamegdi_checks, GUI_GAMEGDI_CHECKS_LEN);
    } else if (strcmp(name, GUI_ICONS_SUITE) == 0) {
        run_gui_status_checks(context, gui_icon_checks, GUI_ICON_CHECKS_LEN);
    } else if (strcmp(name, GUI_SHELL_SUITE) == 0) {
        run_gui_status_checks(context, gui_shell_checks, GUI_SHELL_CHECKS_LEN);
    } else if (strcmp(name, GUI_COMDLG_SUITE) == 0) {
        run_gui_status_checks(context, gui_comdlg_checks, GUI_COMDLG_CHECKS_LEN);
    } else if (strcmp(name, GUI_MEMO_SUITE) == 0) {
        run_gui_status_checks(context, gui_memo_checks, GUI_MEMO_CHECKS_LEN);
    } else if (strcmp(name, GUI_MEMO_KEYS_SUITE) == 0) {
        run_gui_status_checks(context, gui_memo_keys_checks, GUI_MEMO_KEYS_CHECKS_LEN);
    } else if (strcmp(name, GUI_MEMO_MOUSE_SUITE) == 0) {
        run_gui_status_checks(context, gui_memo_mouse_checks, GUI_MEMO_MOUSE_CHECKS_LEN);
    } else if (strcmp(name, GUI_EDIT_READONLY_SUITE) == 0) {
        run_gui_status_checks(context, gui_edit_readonly_checks, GUI_EDIT_READONLY_CHECKS_LEN);
    } else if (strcmp(name, GUI_UNCOVER_SUITE) == 0) {
        run_gui_uncover_checks(context);
    } else if (strcmp(name, GUI_FOREIGN_WINDOW_SUITE) == 0) {
        run_gui_foreign_checks(context, false);
    } else if (strcmp(name, GUI_FOREIGN_STAY_SUITE) == 0) {
        run_gui_foreign_stay_checks(context, false);
    } else if (strcmp(name, GUI_FOREIGN_STAY_SCREENDUMP_SUITE) == 0) {
        run_gui_foreign_stay_checks(context, true);
    } else if (strcmp(name, GUI_FOREIGN_WINDOW_SCREENDUMP_SUITE) == 0) {
        run_gui_foreign_checks(context, true);
    } else if (strcmp(name, GUI_MVP2_SUITE) == 0) {
        run_gui_mvp2_checks(context, &mvp2_fixtures);
    } else if (strcmp(name, GUI_MVP2_SCREENDUMP_SUITE) == 0) {
        run_gui_mvp2_checks(context, &mvp2_fixtures_held);
    } else if (strcmp(name, GUI_MVP2_FAULT_SUITE) == 0) {
        run_gui_mvp2_checks(context, &mvp2_fault);
    } else if (strcmp(name, GUI_MVP2_U02PAINT_SUITE) == 0) {
        run_gui_mvp2_checks(context, &mvp2_u02paint);
    } else if (strcmp(name, GUI_FRAME_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_FRAME_SCENE, false);
    } else if (strcmp(name, GUI_FRAME_SCREENDUMP_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_FRAME_SCENE, true);
    } else if (strcmp(name, GUI_GDI_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_GDI_SCENE, false);
    } else if (strcmp(name, GUI_GDI_SCREENDUMP_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_GDI_SCENE, true);
    } else if (strcmp(name, GUI_DIALOG_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_DIALOG_SCENE, false);
    } else if (strcmp(name, GUI_DIALOG_SCREENDUMP_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_DIALOG_SCENE, true);
    } else if (strcmp(name, GUI_SCROLLBAR_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_SCROLLBAR_SCENE, false);
    } else if (strcmp(name, GUI_SCROLLBAR_SCREENDUMP_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_SCROLLBAR_SCENE, true);
    } else if (strcmp(name, GUI_COMBO_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_COMBO_SCENE, false);
    } else if (strcmp(name, GUI_COMBO_SCREENDUMP_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_COMBO_SCENE, true);
    } else if (strcmp(name, GUI_OWNER_DRAW_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_OWNER_DRAW_SCENE, false);
    } else if (strcmp(name, GUI_OWNER_DRAW_SCREENDUMP_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_OWNER_DRAW_SCENE, true);
    } else if (strcmp(name, GUI_TOOL_WINDOW_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_TOOL_WINDOW_SCENE, false);
    } else if (strcmp(name, GUI_TOOL_WINDOW_SCREENDUMP_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_TOOL_WINDOW_SCENE, true);
    } else if (strcmp(name, GUI_ABOUT_BOX_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_ABOUT_BOX_SCENE, false);
    } else if (strcmp(name, GUI_ABOUT_BOX_SCREENDUMP_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_ABOUT_BOX_SCENE, true);
    } else if (strcmp(name, GUI_BROWSE_BOX_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_BROWSE_BOX_SCENE, false);
    } else if (strcmp(name, GUI_BROWSE_BOX_SCREENDUMP_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_BROWSE_BOX_SCENE, true);
    } else if (strcmp(name, GUI_MOUSE_EVENT_SUITE) == 0) {
        run_gui_status_checks(context, gui_mouse_checks, GUI_MOUSE_CHECKS_LEN);
    } else if (strcmp(name, GUI_KEYBOARD_SUITE) == 0) {
        run_gui_status_checks(context, gui_keyboard_checks, GUI_KEYBOARD_CHECKS_LEN);
    } else if (strcmp(name, GUI_NOTIFY_SUITE) == 0) {
        run_gui_status_checks(context, gui_notify_checks, GUI_NOTIFY_CHECKS_LEN);
    } else if (strcmp(name, GUI_DRAWTEXTEX_SUITE) == 0) {
        run_gui_status_checks(context, gui_drawtextex_checks, GUI_DRAWTEXTEX_CHECKS_LEN);
    } else if (strcmp(name, GUI_HOOKS_SUITE) == 0) {
        run_gui_status_checks(context, gui_hooks_checks, GUI_HOOKS_CHECKS_LEN);
    } else if (strcmp(name, GUI_HOOKS_CBT_SUITE) == 0) {
        run_gui_status_checks(context, gui_hooks_cbt_checks, GUI_HOOKS_CBT_CHECKS_LEN);
    } else if (strcmp(name, GUI_USER_TEXT_SUITE) == 0) {
        run_gui_status_checks(context, gui_user_text_checks, GUI_USER_TEXT_CHECKS_LEN);
    } else if (strcmp(name, GUI_USER_QUEUE_SUITE) == 0) {
        run_gui_status_checks(context, gui_user_queue_checks, GUI_USER_QUEUE_CHECKS_LEN);
    } else if (strcmp(name, GUI_USER_WINDOWS_SUITE) == 0) {
        run_gui_status_checks(context, gui_user_windows_checks, GUI_USER_WINDOWS_CHECKS_LEN);
    } else if (strcmp(name, GUI_PALETTE_SUITE) == 0) {
        run_gui_status_checks(context, gui_palette_checks, GUI_PALETTE_CHECKS_LEN);
    } else if (strcmp(name, GUI_GDI_PAINT_SUITE) == 0) {
        run_gui_status_checks(context, gui_gdi_paint_checks, GUI_GDI_PAINT_CHECKS_LEN);
    } else if (strcmp(name, GUI_METAFILE_SUITE) == 0) {
        run_gui_status_checks(context, gui_metafile_checks, GUI_METAFILE_CHECKS_LEN);
    } else if (strcmp(name, GUI_GDI_STATE_SUITE) == 0) {
        run_gui_status_checks(context, gui_gdi_state_checks, GUI_GDI_STATE_CHECKS_LEN);
    } else if (strcmp(name, GUI_SECTION_SUITE) == 0) {
        run_gui_status_checks(context, gui_section_checks, GUI_SECTION_CHECKS_LEN);
    } else if (strcmp(name, GUI_SECTION_COST_SUITE) == 0) {
        run_gui_section_cost(context);
    } else if (strcmp(name, GUI_ITEMS_ACROSS_SUITE) == 0) {
        run_gui_status_checks(context, gui_items_across_checks, GUI_ITEMS_ACROSS_CHECKS_LEN);
    } else if (strcmp(name, GUI_WALLPAPER_SUITE) == 0) {
        run_gui_wallpaper_checks(context);
    } else if (strcmp(name, GUI_GRAY_SUITE) == 0) {
        run_gui_status_checks(context, gui_gray_checks, GUI_GRAY_CHECKS_LEN);
    } else if (strcmp(name, GUI_HIDE_RULES_SUITE) == 0) {
        run_gui_status_checks(context, gui_hide_rules_checks, GUI_HIDE_RULES_CHECKS_LEN);
    } else if (strcmp(name, GUI_ARC_SUITE) == 0) {
        run_gui_status_checks(context, gui_arc_checks, GUI_ARC_CHECKS_LEN);
    } else if (strcmp(name, GUI_METAFILE_TEXT_SUITE) == 0) {
        run_gui_status_checks(context, gui_metafile_text_checks, GUI_METAFILE_TEXT_CHECKS_LEN);
    } else if (strcmp(name, GUI_COMBO_OWNER_SUITE) == 0) {
        run_gui_status_checks(context, gui_combo_owner_checks, GUI_COMBO_OWNER_CHECKS_LEN);
    } else if (strcmp(name, GUI_COMBO_SIMPLE_SUITE) == 0) {
        run_gui_status_checks(context, gui_combo_simple_checks, GUI_COMBO_SIMPLE_CHECKS_LEN);
    } else if (strcmp(name, GUI_SCROLLBAR_BRUSH_SUITE) == 0) {
        run_gui_status_checks(context, gui_scrollbar_brush_checks, GUI_SCROLLBAR_BRUSH_CHECKS_LEN);
    } else if (strcmp(name, GUI_MADE_TEXT_SUITE) == 0) {
        run_gui_status_checks(context, gui_made_text_checks, GUI_MADE_TEXT_CHECKS_LEN);
    } else if (strcmp(name, GUI_LIST_MANY_SUITE) == 0) {
        run_gui_status_checks(context, gui_list_many_checks, GUI_LIST_MANY_CHECKS_LEN);
    } else if (strcmp(name, GUI_LISTBOX_TABS_SUITE) == 0) {
        run_gui_status_checks(context, gui_listbox_tabs_checks, GUI_LISTBOX_TABS_CHECKS_LEN);
    } else if (strcmp(name, GUI_LIST_HEIGHTS_SUITE) == 0) {
        run_gui_status_checks(context, gui_list_heights_checks, GUI_LIST_HEIGHTS_CHECKS_LEN);
    } else if (strcmp(name, GUI_MANY_DCS_SUITE) == 0) {
        run_gui_status_checks(context, gui_many_dcs_checks, GUI_MANY_DCS_CHECKS_LEN);
    } else if (strcmp(name, GUI_MAPPED_COPY_SUITE) == 0) {
        run_gui_status_checks(context, gui_mapped_copy_checks, GUI_MAPPED_COPY_CHECKS_LEN);
    } else if (strcmp(name, GUI_EDIT_SCROLL_SUITE) == 0) {
        run_gui_status_checks(context, gui_edit_scroll_checks, GUI_EDIT_SCROLL_CHECKS_LEN);
    } else if (strcmp(name, GUI_EDIT_SELECT_SUITE) == 0) {
        run_gui_status_checks(context, gui_edit_select_checks, GUI_EDIT_SELECT_CHECKS_LEN);
    } else if (strcmp(name, GUI_WORDPAD_USER_SUITE) == 0) {
        run_gui_status_checks(context, gui_wordpad_user_checks, GUI_WORDPAD_USER_CHECKS_LEN);
    } else if (strcmp(name, GUI_WORDPAD_GDI_SUITE) == 0) {
        run_gui_status_checks(context, gui_wordpad_gdi_checks, GUI_WORDPAD_GDI_CHECKS_LEN);
    } else if (strcmp(name, GUI_CLIP_VIEWER_SUITE) == 0) {
        run_gui_status_checks(context, gui_clip_viewer_checks, GUI_CLIP_VIEWER_CHECKS_LEN);
    } else if (strcmp(name, GUI_LOOP_FILTERS_SUITE) == 0) {
        run_gui_status_checks(context, gui_loop_filters_checks, GUI_LOOP_FILTERS_CHECKS_LEN);
    } else if (strcmp(name, GUI_BOX_INIT_SUITE) == 0) {
        run_gui_status_checks(context, gui_box_init_checks, GUI_BOX_INIT_CHECKS_LEN);
    } else if (strcmp(name, GUI_DIALOG_FOCUS_SUITE) == 0) {
        run_gui_status_checks(context, gui_dialog_focus_checks, GUI_DIALOG_FOCUS_CHECKS_LEN);
    } else if (strcmp(name, GUI_CHILD_ORDER_SUITE) == 0) {
        run_gui_status_checks(context, gui_child_order_checks, GUI_CHILD_ORDER_CHECKS_LEN);
    } else if (strcmp(name, GUI_CAPTION_ICON_SUITE) == 0) {
        run_gui_status_checks(context, gui_caption_icon_checks, GUI_CAPTION_ICON_CHECKS_LEN);
    } else if (strcmp(name, GUI_SYSTEM_COLORS_SUITE) == 0) {
        run_gui_status_checks(context, gui_system_colors_checks, GUI_SYSTEM_COLORS_CHECKS_LEN);
    } else if (strcmp(name, GUI_DRAW_CAPTION_SUITE) == 0) {
        run_gui_status_checks(context, gui_draw_caption_checks, GUI_DRAW_CAPTION_CHECKS_LEN);
    } else if (strcmp(name, GUI_SIMPLE_STATIC_SUITE) == 0) {
        run_gui_status_checks(context, gui_simple_static_checks, GUI_SIMPLE_STATIC_CHECKS_LEN);
    } else if (strcmp(name, GUI_CONTROL_MESSAGES_SUITE) == 0) {
        run_gui_status_checks(context, gui_control_messages_checks,
                              GUI_CONTROL_MESSAGES_CHECKS_LEN);
    } else if (strcmp(name, GUI_PEEK_INPUT_SUITE) == 0) {
        run_gui_status_checks(context, gui_peek_input_checks, GUI_PEEK_INPUT_CHECKS_LEN);
    } else if (strcmp(name, GUI_WHEEL_SUITE) == 0) {
        run_gui_status_checks(context, gui_wheel_checks, GUI_WHEEL_CHECKS_LEN);
    } else if (strcmp(name, GUI_WHEEL_LINES_SUITE) == 0) {
        run_gui_status_checks(context, gui_wheel_lines_checks, GUI_WHEEL_LINES_CHECKS_LEN);
    } else if (strcmp(name, GUI_WHEEL_CONTROLS_SUITE) == 0) {
        run_gui_status_checks(context, gui_wheel_controls_checks, GUI_WHEEL_CONTROLS_CHECKS_LEN);
    } else if (strcmp(name, GUI_MENU_TIMERS_SUITE) == 0) {
        run_gui_status_checks(context, gui_menu_timers_checks, GUI_MENU_TIMERS_CHECKS_LEN);
    } else if (strcmp(name, GUI_RESIZE_CHILDREN_SUITE) == 0) {
        run_gui_status_checks(context, gui_resize_children_checks, GUI_RESIZE_CHILDREN_CHECKS_LEN);
    } else if (strcmp(name, GUI_MONO_BRUSH_SUITE) == 0) {
        run_gui_status_checks(context, gui_mono_brush_checks, GUI_MONO_BRUSH_CHECKS_LEN);
    } else if (strcmp(name, GUI_PAGES_SUITE) == 0) {
        run_gui_status_checks(context, gui_pages_checks, GUI_PAGES_CHECKS_LEN);
    } else if (strcmp(name, USER_MENUEX_SUITE) == 0) {
        run_gui_status_checks(context, user_menuex_checks, USER_MENUEX_CHECKS_LEN);
    } else if (strcmp(name, USER_MENU_LEVELS_SUITE) == 0) {
        run_gui_status_checks(context, user_menu_levels_checks, USER_MENU_LEVELS_CHECKS_LEN);
    } else if (strcmp(name, USER_MENU_CASCADE_SUITE) == 0) {
        run_gui_status_checks(context, user_menu_cascade_checks, USER_MENU_CASCADE_CHECKS_LEN);
    } else if (strcmp(name, USER_MENU_CROSSING_SUITE) == 0) {
        run_gui_status_checks(context, user_menu_crossing_checks, USER_MENU_CROSSING_CHECKS_LEN);
    } else if (strcmp(name, USER_MENU_PAINT_SUITE) == 0) {
        run_gui_status_checks(context, user_menu_paint_checks, USER_MENU_PAINT_CHECKS_LEN);
    } else if (strcmp(name, USER_MENU_SENDS_SUITE) == 0) {
        run_gui_status_checks(context, user_menu_sends_checks, USER_MENU_SENDS_CHECKS_LEN);
    } else if (strcmp(name, GUI_CLIP_PAINT_SUITE) == 0) {
        run_gui_status_checks(context, gui_clip_paint_checks, GUI_CLIP_PAINT_CHECKS_LEN);
    } else if (strcmp(name, GUI_CLIP_CARRY_SUITE) == 0) {
        run_gui_status_checks(context, gui_clip_carry_checks, GUI_CLIP_CARRY_CHECKS_LEN);
    } else if (strcmp(name, GUI_MENU_WAITS_SUITE) == 0) {
        run_gui_status_checks(context, gui_menu_waits_checks, GUI_MENU_WAITS_CHECKS_LEN);
    } else if (strcmp(name, GUI_MENU_BUTTONS_SUITE) == 0) {
        run_gui_status_checks(context, gui_menu_buttons_checks, GUI_MENU_BUTTONS_CHECKS_LEN);
    } else if (strcmp(name, GUI_ICON_MENU_SUITE) == 0) {
        run_gui_status_checks(context, gui_icon_menu_checks, GUI_ICON_MENU_CHECKS_LEN);
    } else if (strcmp(name, GUI_MDI_SUITE) == 0) {
        run_gui_status_checks(context, gui_mdi_checks, GUI_MDI_CHECKS_LEN);
    } else if (strcmp(name, GUI_MDI_RULES_SUITE) == 0) {
        run_gui_status_checks(context, gui_mdi_rules_checks, GUI_MDI_RULES_CHECKS_LEN);
    } else if (strcmp(name, GUI_MDI_FRAME_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_MDI_FRAME_SCENE, false);
    } else if (strcmp(name, GUI_MDI_FRAME_SCREENDUMP_SUITE) == 0) {
        run_gui_frame_checks(context, GUI_MDI_FRAME_SCENE, true);
    } else if (strcmp(name, GUI_BOX_INDIRECT_SUITE) == 0) {
        run_gui_status_checks(context, gui_box_indirect_checks, GUI_BOX_INDIRECT_CHECKS_LEN);
    } else if (strcmp(name, GUI_BOX_LAYOUT_SUITE) == 0) {
        run_gui_status_checks(context, gui_box_layout_checks, GUI_BOX_LAYOUT_CHECKS_LEN);
    } else if (strcmp(name, GUI_HELD_DC_SUITE) == 0) {
        run_gui_status_checks(context, gui_held_dc_checks, GUI_HELD_DC_CHECKS_LEN);
    } else if (strcmp(name, GUI_OWN_DC_SUITE) == 0) {
        run_gui_status_checks(context, gui_own_dc_checks, GUI_OWN_DC_CHECKS_LEN);
    } else if (strcmp(name, GUI_GIVEN_DC_SUITE) == 0) {
        run_gui_status_checks(context, gui_given_dc_checks, GUI_GIVEN_DC_CHECKS_LEN);
    } else if (strcmp(name, GUI_EMPTY_BAR_SUITE) == 0) {
        run_gui_status_checks(context, gui_empty_bar_checks, GUI_EMPTY_BAR_CHECKS_LEN);
    } else if (strcmp(name, GUI_FRAME_STYLES_SUITE) == 0) {
        run_gui_status_checks(context, gui_frame_styles_checks, GUI_FRAME_STYLES_CHECKS_LEN);
    } else if (strcmp(name, GUI_MANY_CLASSES_SUITE) == 0) {
        run_gui_status_checks(context, gui_many_classes_checks, GUI_MANY_CLASSES_CHECKS_LEN);
    } else if (strcmp(name, GUI_BOX_ANSWERS_SUITE) == 0) {
        run_gui_status_checks(context, gui_box_answers_checks, GUI_BOX_ANSWERS_CHECKS_LEN);
    } else if (strcmp(name, GUI_RUNTIME_DRAW_SUITE) == 0) {
        run_gui_status_checks(context, gui_runtime_draw_checks, GUI_RUNTIME_DRAW_CHECKS_LEN);
    } else if (strcmp(name, USER_ENUM_PROPS_SUITE) == 0) {
        run_gui_status_checks(context, user_enum_props_checks, USER_ENUM_PROPS_CHECKS_LEN);
    } else if (strcmp(name, USER_RUNTIME_CALLS_SUITE) == 0) {
        run_gui_status_checks(context, user_runtime_calls_checks, USER_RUNTIME_CALLS_CHECKS_LEN);
    } else if (strcmp(name, USER_CHAR_CLASS_SUITE) == 0) {
        run_gui_status_checks(context, user_char_class_checks, USER_CHAR_CLASS_CHECKS_LEN);
    } else if (strcmp(name, GUI_FATAL_BOX_SUITE) == 0) {
        run_gui_status_checks(context, gui_fatal_box_checks, GUI_FATAL_BOX_CHECKS_LEN);
    } else if (strcmp(name, GUI_BOX_FACE_SUITE) == 0) {
        run_gui_status_checks(context, gui_box_face_checks, GUI_BOX_FACE_CHECKS_LEN);
    } else if (strcmp(name, GUI_RAISE_ACROSS_SUITE) == 0) {
        run_gui_status_checks(context, gui_raise_across_checks, GUI_RAISE_ACROSS_CHECKS_LEN);
    } else if (strcmp(name, GUI_GROUP_RAISE_SUITE) == 0) {
        run_gui_status_checks(context, gui_group_raise_checks, GUI_GROUP_RAISE_CHECKS_LEN);
    } else if (strcmp(name, GUI_BUSY_ACTIVATION_SUITE) == 0) {
        run_gui_status_checks(context, gui_busy_activation_checks, GUI_BUSY_ACTIVATION_CHECKS_LEN);
    } else if (strcmp(name, GUI_LATE_FOCUS_SUITE) == 0) {
        run_gui_status_checks(context, gui_late_focus_checks, GUI_LATE_FOCUS_CHECKS_LEN);
    } else if (strcmp(name, GUI_BAR_SHOWN_SUITE) == 0) {
        run_gui_status_checks(context, gui_bar_shown_checks, GUI_BAR_SHOWN_CHECKS_LEN);
    } else if (strcmp(name, GUI_EDIT_HOLLOW_SUITE) == 0) {
        run_gui_status_checks(context, gui_edit_hollow_checks, GUI_EDIT_HOLLOW_CHECKS_LEN);
    } else if (strcmp(name, GUI_CLICK_ACTIVATE_SUITE) == 0) {
        run_gui_click_activate_checks(context, false);
    } else if (strcmp(name, GUI_CLICK_ACTIVATE_SCREENDUMP_SUITE) == 0) {
        run_gui_click_activate_checks(context, true);
    } else if (strcmp(name, GUI_CLICK_SUITE) == 0) {
        run_gui_input_checks(context, GUI_CLICK_SCENE, false, 0);
    } else if (strcmp(name, GUI_CLICK_SCREENDUMP_SUITE) == 0) {
        run_gui_input_checks(context, GUI_CLICK_SCENE, true, 0);
    } else if (strcmp(name, GUI_CALC_SUITE) == 0) {
        run_gui_input_checks(context, GUI_CALC_SCENE, false, CALC_DISPLAY_ID);
    } else if (strcmp(name, GUI_CALC_SCREENDUMP_SUITE) == 0) {
        run_gui_input_checks(context, GUI_CALC_SCENE, true, CALC_DISPLAY_ID);
    } else if (strcmp(name, GUI_CALC_SCIENTIFIC_SUITE) == 0) {
        run_gui_input_checks(context, GUI_CALC_SCIENTIFIC_SCENE, false, CALC_SCIENTIFIC_DISPLAY_ID);
    } else if (strcmp(name, GUI_NOTEPAD_CALC_SUITE) == 0) {
        run_gui_notepad_calc_checks(context);
    } else if (strcmp(name, GUI_NOTEPAD_FILE_SUITE) == 0) {
        run_gui_notepad_file_checks(context);
    } else if (strcmp(name, GUI_NOTEPAD_SUITE) == 0) {
        run_gui_input_answered(context, GUI_NOTEPAD_SCENE, false, NOTEPAD_EDIT_ID,
                               notepad_dont_save, NOTEPAD_DONT_SAVE_LEN);
    } else if (strcmp(name, GUI_NOTEPAD_SCREENDUMP_SUITE) == 0) {
        run_gui_input_answered(context, GUI_NOTEPAD_SCENE, true, NOTEPAD_EDIT_ID, notepad_dont_save,
                               NOTEPAD_DONT_SAVE_LEN);
    } else if (strcmp(name, GUI_NOTEPAD_TYPE_SUITE) == 0 ||
               strcmp(name, GUI_NOTEPAD_TYPE_SCREENDUMP_SUITE) == 0) {
        run_gui_input_answered(context, GUI_NOTEPAD_TYPE_SCENE,
                               strcmp(name, GUI_NOTEPAD_TYPE_SCREENDUMP_SUITE) == 0,
                               NOTEPAD_EDIT_ID, notepad_dont_save, NOTEPAD_DONT_SAVE_LEN);
    } else if (strcmp(name, GUI_NOTEPAD_WRAP_SUITE) == 0 ||
               strcmp(name, GUI_NOTEPAD_WRAP_SCREENDUMP_SUITE) == 0) {
        run_gui_input_answered(context, GUI_NOTEPAD_WRAP_SCENE,
                               strcmp(name, GUI_NOTEPAD_WRAP_SCREENDUMP_SUITE) == 0,
                               NOTEPAD_EDIT_ID, notepad_dont_save, NOTEPAD_DONT_SAVE_LEN);
    } else if (strcmp(name, GUI_NOTEPAD_FINAL_SUITE) == 0 ||
               strcmp(name, GUI_NOTEPAD_FINAL_SCREENDUMP_SUITE) == 0) {
        run_gui_input_answered(context, GUI_NOTEPAD_FINAL_SCENE,
                               strcmp(name, GUI_NOTEPAD_FINAL_SCREENDUMP_SUITE) == 0,
                               NOTEPAD_EDIT_ID, notepad_dont_save, NOTEPAD_DONT_SAVE_LEN);
    } else if (strcmp(name, GUI_NOTEPAD_FIND_SUITE) == 0 ||
               strcmp(name, GUI_NOTEPAD_FIND_SCREENDUMP_SUITE) == 0) {
        run_gui_input_answered(context, GUI_NOTEPAD_FIND_SCENE,
                               strcmp(name, GUI_NOTEPAD_FIND_SCREENDUMP_SUITE) == 0,
                               NOTEPAD_EDIT_ID, notepad_dont_save, NOTEPAD_DONT_SAVE_LEN);
    } else if (strcmp(name, GUI_GRIP_SUITE) == 0 || strcmp(name, GUI_GRIP_SCREENDUMP_SUITE) == 0) {
        run_gui_input_checks(context, GUI_GRIP_SCENE, strcmp(name, GUI_GRIP_SCREENDUMP_SUITE) == 0,
                             0);
    } else if (strcmp(name, GUI_MEMO_SCROLL_SUITE) == 0 ||
               strcmp(name, GUI_MEMO_SCROLL_SCREENDUMP_SUITE) == 0) {
        run_gui_input_answered(context, GUI_MEMO_SCROLL_SCENE,
                               strcmp(name, GUI_MEMO_SCROLL_SCREENDUMP_SUITE) == 0,
                               MEMO_SCROLL_EDIT_ID, NULL, 0);
    } else if (strcmp(name, GUI_EDIT_CONTEXT_SUITE) == 0 ||
               strcmp(name, GUI_EDIT_CONTEXT_SCREENDUMP_SUITE) == 0) {
        run_gui_input_answered(context, GUI_EDIT_CONTEXT_SCENE,
                               strcmp(name, GUI_EDIT_CONTEXT_SCREENDUMP_SUITE) == 0,
                               EDIT_CONTEXT_EDIT_ID, edit_context_escape, EDIT_CONTEXT_ESCAPE_LEN);
    } else if (strcmp(name, GUI_KEYBOARD_MENU_SUITE) == 0 ||
               strcmp(name, GUI_KEYBOARD_MENU_SCREENDUMP_SUITE) == 0) {
        run_gui_input_answered(
            context, GUI_KEYBOARD_MENU_SCENE, strcmp(name, GUI_KEYBOARD_MENU_SCREENDUMP_SUITE) == 0,
            EDIT_CONTEXT_EDIT_ID, keyboard_menu_escape, KEYBOARD_MENU_ESCAPE_LEN);
    } else if (strcmp(name, GUI_NOTEPAD_SCROLL_SUITE) == 0 ||
               strcmp(name, GUI_NOTEPAD_SCROLL_SCREENDUMP_SUITE) == 0) {
        run_gui_input_answered(context, GUI_NOTEPAD_SCROLL_SCENE,
                               strcmp(name, GUI_NOTEPAD_SCROLL_SCREENDUMP_SUITE) == 0,
                               NOTEPAD_EDIT_ID, notepad_dont_save, NOTEPAD_DONT_SAVE_LEN);
    } else if (strcmp(name, GUI_TYPE_SUITE) == 0) {
        run_gui_input_checks(context, GUI_TYPE_SCENE, false, 0);
    } else if (strcmp(name, GUI_TYPE_SCREENDUMP_SUITE) == 0) {
        run_gui_input_checks(context, GUI_TYPE_SCENE, true, 0);
    } else if (strcmp(name, GUI_WINDOW_SUITE) == 0) {
        run_gui_input_checks(context, GUI_WINDOW_SCENE, false, 0);
    } else if (strcmp(name, GUI_WINDOW_SCREENDUMP_SUITE) == 0) {
        run_gui_input_checks(context, GUI_WINDOW_SCENE, true, 0);
    } else if (strcmp(name, GUI_SETUP_SCREENDUMP_SUITE) == 0) {
        run_gui_input_answered(context, GUI_SETUP_SCENE, true, 0, setup_quit_yes,
                               SETUP_QUIT_YES_LEN);
    } else if (strcmp(name, GUI_CLOSE_SUITE) == 0) {
        run_gui_close_checks(context);
    } else if (!gfx_suites_run(name, context)) {
        input_suites_run(name, context);
    }
#endif

    finish_program(context);
}
