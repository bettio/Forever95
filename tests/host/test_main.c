/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

typedef struct
{
    const char *name;
    void (*run)(void);
} Suite;

/*
 * One suite per line, so adding a suite is a one-line change. Left alone,
 * clang-format packs an even number of entries into two columns.
 */
/* clang-format off */
static const Suite suites[] = {
    {"libk", test_libk},
    {"boot_info", test_boot_info},
    {"f95_boot", test_f95_boot},
    {"cab_read", test_cab_read},
    {"cab_index", test_cab_index},
    {"f95_setup", test_f95_setup},
    {"f95_components", test_f95_components},
    {"setup_look", test_setup_look},
    {"setup_mbr", test_setup_mbr},
    {"setup_zip", test_setup_zip},
    {"setup_freedos", test_setup_freedos},
    {"setup_volume", test_setup_volume},
    {"setup_packages", test_setup_packages},
    {"setup_target", test_setup_target},
    {"boot_objects", test_boot_objects},
    {"phys", test_phys},
    {"frames", test_frames},
    {"vm", test_vm},
    {"user_access", test_user_access},
    {"kernel_stacks", test_kernel_stacks},
    {"regions", test_regions},
    {"address_space", test_address_space},
    {"pe", test_pe},
    {"imports", test_imports},
    {"handles", test_handles},
    {"tls", test_tls},
    {"threads", test_threads},
    {"process_pool", test_process_pool},
    {"run_queue", test_run_queue},
    {"deadlines", test_deadlines},
    {"kernel_lock", test_kernel_lock},
    {"wait_queue", test_wait_queue},
    {"object_pool", test_object_pool},
    {"section_code", test_section_code},
    {"shared_objects", test_shared_objects},
    {"shared_views", test_shared_views},
    {"atoms", test_atoms},
    {"registry", test_registry},
    {"heap", test_heap},
    {"global_memory", test_global_memory},
    {"profile", test_profile},
    {"hive", test_hive},
    {"step_time", test_step_time},
    {"calendar", test_calendar},
    {"muldiv", test_muldiv},
    {"locale", test_locale},
    {"sort", test_sort},
    {"wsprintf", test_wsprintf},
    {"gui_atom", test_gui_atom},
    {"gui_arrange", test_gui_arrange},
    {"gui_screen", test_gui_screen},
    {"gui_mdi", test_gui_mdi},
    {"gui_next_active", test_gui_next_active},
    {"gui_menu_cascade", test_gui_menu_cascade},
    {"gui_shell_hook", test_gui_shell_hook},
    {"gui_switch", test_gui_switch},
    {"icon_layout", test_icon_layout},
    {"folder_text", test_folder_text},
    {"progman_parse", test_progman_parse},
    {"console_fonts", test_console_fonts},
    {"change_watch", test_change_watch},
    {"file_named", test_file_named},
    {"recycle", test_recycle},
    {"shell_link", test_shell_link},
    {"path_compact", test_path_compact},
    {"format_message", test_format_message},
    {"gui_prop", test_gui_prop},
    {"gui_hook", test_gui_hook},
    {"gui_table", test_gui_table},
    {"gui_hot_key", test_gui_hot_key},
    {"gui_attach", test_gui_attach},
    {"gui_button", test_gui_button},
    {"gui_clipboard", test_gui_clipboard},
    {"file_title", test_file_title},
    {"ddraw_format", test_ddraw_format},
    {"ddraw_caps", test_ddraw_caps},
    {"ddraw_modes", test_ddraw_modes},
    {"ddraw_palette", test_ddraw_palette},
    {"ddraw_clip", test_ddraw_clip},
    {"ddraw_rows", test_ddraw_rows},
    {"ddraw_level", test_ddraw_level},
    {"ddraw_layout", test_ddraw_layout},
    {"ddraw_blit", test_ddraw_blit},
    {"ddraw_chain", test_ddraw_chain},
    {"ddraw_refresh", test_ddraw_refresh},
    {"mixer_streams", test_mixer_streams},
    {"dsound_rules", test_dsound_rules},
    {"midi_song", test_midi_song},
    {"fm_synth", test_fm_synth},
    {"file_path", test_file_path},
    {"console_screen", test_console_screen},
    {"console_input", test_console_input},
    {"gui_text", test_gui_text},
    {"gui_listbox", test_gui_listbox},
    {"gui_tree", test_gui_tree},
    {"gui_dde", test_gui_dde},
    {"gui_combo", test_gui_combo},
    {"gui_caret", test_gui_caret},
    {"gui_defer", test_gui_defer},
    {"gui_draw_text", test_gui_draw_text},
    {"gui_scrollbar", test_gui_scrollbar},
    {"char_device", test_char_device},
    {"kernel_log", test_kernel_log},
    {"component_elf", test_component_elf},
    {"start_list", test_start_list},
    {"pci", test_pci},
    {"net_queue", test_net_queue},
    {"random_pool", test_random_pool},
    {"tcpip_fibers", test_tcpip_fibers},
    {"tcpip_heap", test_tcpip_heap},
    {"tcpip_locks", test_tcpip_locks},
    {"tcpip_log", test_tcpip_log},
    {"tcpip_pools", test_tcpip_pools},
    {"tcpip_server", test_tcpip_server},
    {"tcpip_card", test_tcpip_card},
    {"tcpip_address", test_tcpip_address},
    {"tcpip_names", test_tcpip_names},
    {"rtl8139", test_rtl8139},
    {"rtl8139_ring", test_rtl8139_ring},
    {"disk_image", test_disk_image},
    {"fat_match", test_fat_match},
    {"fat_partition", test_fat_partition},
    {"sharing", test_sharing},
    {"iso9660", test_iso9660},
    {"device_names", test_device_names},
    {"disk_shape", test_disk_shape},
    {"volume_lock", test_volume_lock},
    {"net_link", test_net_link},
    {"socket_table", test_socket_table},
    {"reloc", test_reloc},
    {"codepage", test_codepage},
    {"exports", test_exports},
    {"pe_resource", test_pe_resource},
    {"k32_registry", test_k32_registry},
    {"k32_image", test_k32_image},
    {"gfx_surface", test_gfx_surface},
    {"gfx_draw", test_gfx_draw},
    {"gfx_shape", test_gfx_shape},
    {"gfx_bitmap", test_gfx_bitmap},
    {"sha256", test_sha256},
    {"gfx_hash", test_gfx_hash},
    {"gfx_text", test_gfx_text},
    {"gfx_font", test_gfx_font},
    {"gui_font", test_gui_font},
    {"gfx_cursor", test_gfx_cursor},
    {"gfx_icon", test_gfx_icon},
    {"gui_icon", test_gui_icon},
    {"gfx_scene", test_gfx_scene},
    {"device_map", test_device_map},
    {"card_memory", test_card_memory},
    {"lfb", test_lfb},
    {"gui_ops", test_gui_ops},
    {"gui_window", test_gui_window},
    {"gui_queue", test_gui_queue},
    {"gui_paint", test_gui_paint},
    {"gui_edge", test_gui_edge},
    {"gui_frame", test_gui_frame},
    {"gui_metrics", test_gui_metrics},
    {"gui_region", test_gui_region},
    {"gui_rgn", test_gui_rgn},
    {"gui_input", test_gui_input},
    {"gui_keyboard", test_gui_keyboard},
    {"gui_gdi", test_gui_gdi},
    {"gui_mapping", test_gui_mapping},
    {"gui_path", test_gui_path},
    {"gui_menu", test_gui_menu},
    {"gui_text_store", test_gui_text_store},
    {"gui_template", test_gui_template},
    {"gui_dialog", test_gui_dialog},
    {"input_gather", test_input_gather},
    {"input_ring", test_input_ring},
    {"ps2_keyboard", test_ps2_keyboard},
    {"ps2_mouse", test_ps2_mouse},
    {"trap_frame", test_trap_frame},
    {"ldt_check", test_ldt_check},
    {"rtc_moment", test_rtc_moment},
    {"executable", test_executable},
    {"vm86", test_vm86},
    {"decode16", test_decode16},
    {"fault16", test_fault16},
    {"faultbox", test_faultbox},
    {"vmhost_cpu", test_vmhost_cpu},
    {"vmhost_segments", test_vmhost_segments},
    {"vmhost_protected", test_vmhost_protected},
    {"vmhost_command", test_vmhost_command},
    {"vmhost_load", test_vmhost_load},
    {"vmhost_dos", test_vmhost_dos},
    {"vmhost_memory", test_vmhost_memory},
    {"vmhost_pc", test_vmhost_pc},
    {"vmhost_machine", test_vmhost_machine},
    {"vmhost_video", test_vmhost_video},
    {"vmhost_vga", test_vmhost_vga},
    {"vmhost_picture", test_vmhost_picture},
    {"vmhost_vesa", test_vmhost_vesa},
    {"vmhost_planes", test_vmhost_planes},
    {"vmhost_glyphs", test_vmhost_glyphs},
    {"vmhost_pointer", test_vmhost_pointer},
    {"vmhost_cmos", test_vmhost_cmos},
    {"vmhost_adlib", test_vmhost_adlib},
    {"vmhost_dma", test_vmhost_dma},
    {"vmhost_ring", test_vmhost_ring},
    {"vmhost_searches", test_vmhost_searches},
    {"vmhost_soundblaster", test_vmhost_soundblaster},
    {"display_vbe", test_display_vbe},
    {"display_present", test_display_present},
    {"vmhost_keyboard", test_vmhost_keyboard},
    {"vmhost_mouse", test_vmhost_mouse},
    {"vmhost_packet", test_vmhost_packet},
    {"vmhost_xms", test_vmhost_xms},
    {"vmhost_dpmi", test_vmhost_dpmi},
    {"vmhost_dpmi_dos", test_vmhost_dpmi_dos},
    {"vmhost_dpmi_faults", test_vmhost_dpmi_faults},
    {"vmhost_dpmi_memory", test_vmhost_dpmi_memory},
    {"vmhost_dpmi_real", test_vmhost_dpmi_real},
    {"vmhost_appsinf", test_vmhost_appsinf},
    {"vmhost_pif", test_vmhost_pif},
    {"vmhost_process", test_vmhost_process},
    {"w16_modules", test_w16_modules},
    {"w16_global", test_w16_global},
    {"w16_local", test_w16_local},
    {"w16_ne", test_w16_ne},
    {"w16_load", test_w16_load},
    {"w16_task", test_w16_task},
    {"w16_system", test_w16_system},
    {"w16_lz", test_w16_lz},
    {"w16_entry", test_w16_entry},
    {"w16_float", test_w16_float},
    {"w16_user", test_w16_user},
    {"w16_res", test_w16_res},
    {"w16_ne_resource", test_w16_ne_resource},
    {"w16_handles", test_w16_handles},
    {"w16_proc", test_w16_proc},
    {"w16_msg", test_w16_msg},
};
/* clang-format on */

#define SUITES_LEN (sizeof(suites) / sizeof(suites[0]))

static int run_named(const char *name)
{
    for (size_t i = 0; i < SUITES_LEN; i++) {
        if (strcmp(suites[i].name, name) == 0) {
            suites[i].run();
            return 0;
        }
    }

    printf("unknown suite \"%s\"\n", name);

    return 1;
}

int main(int argc, char **argv)
{
    if (argc > 1) {
        if (run_named(argv[1]) != 0) {
            return 1;
        }
    } else {
        for (size_t i = 0; i < SUITES_LEN; i++) {
            suites[i].run();
        }
    }

    int failures = host_failures();
    if (failures != 0) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }

    printf("all host checks passed\n");

    return 0;
}
