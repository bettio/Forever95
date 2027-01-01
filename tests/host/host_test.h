/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _HOST_TEST_H_
#define _HOST_TEST_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Record the outcome of one check
 *
 * A failing check prints its name and keeps going, so one run reports every
 * failure rather than only the first.
 *
 * @param what Name of the check, used only in the failure message
 * @param passed Whether the check held
 */
void host_expect(const char *what, bool passed);

void host_expect_string(const char *what, const char *actual, const char *expected);

/**
 * @brief Check the sign of a comparison result
 *
 * Comparison functions are only contracted to return a sign, so the tests
 * must not depend on the magnitude.
 *
 * @param expected_sign -1, 0 or 1
 */
void host_expect_sign(const char *what, int actual, int expected_sign);

void host_expect_u32(const char *what, uint32_t actual, uint32_t expected);

void host_expect_u64(const char *what, uint64_t actual, uint64_t expected);

/**
 * @brief Number of checks that have failed so far
 */
int host_failures(void);

void test_libk(void);

void test_boot_info(void);
void test_f95_boot(void);
void test_cab_read(void);
void test_cab_index(void);
void test_f95_setup(void);
void test_f95_components(void);
void test_setup_look(void);
void test_setup_mbr(void);
void test_setup_zip(void);
void test_setup_freedos(void);
void test_setup_volume(void);
void test_setup_packages(void);
void test_setup_target(void);

void test_boot_objects(void);

void test_phys(void);

void test_frames(void);

void test_vm(void);

void test_kernel_stacks(void);

void test_threads(void);
void test_process_pool(void);
void test_run_queue(void);
void test_deadlines(void);
void test_kernel_lock(void);
void test_wait_queue(void);
void test_shared_objects(void);
void test_shared_views(void);
void test_atoms(void);
void test_registry(void);
void test_hive(void);
void test_step_time(void);
void test_object_pool(void);
void test_section_code(void);
void test_heap(void);
void test_global_memory(void);
void test_profile(void);
void test_calendar(void);
void test_muldiv(void);
void test_locale(void);
void test_sort(void);
void test_wsprintf(void);
void test_gui_atom(void);
void test_gui_arrange(void);
void test_gui_screen(void);
void test_gui_mdi(void);
void test_gui_next_active(void);
void test_gui_menu_cascade(void);
void test_gui_shell_hook(void);
void test_gui_switch(void);
void test_icon_layout(void);
void test_folder_text(void);
void test_progman_parse(void);
void test_console_fonts(void);
void test_change_watch(void);
void test_file_named(void);
void test_recycle(void);
void test_shell_link(void);
void test_path_compact(void);
void test_format_message(void);
void test_gui_prop(void);
void test_gui_hook(void);
void test_gui_table(void);
void test_gui_hot_key(void);
void test_gui_attach(void);
void test_gui_button(void);
void test_gui_clipboard(void);
void test_file_title(void);
void test_ddraw_format(void);
void test_ddraw_caps(void);
void test_ddraw_modes(void);
void test_ddraw_palette(void);
void test_ddraw_clip(void);
void test_ddraw_rows(void);
void test_ddraw_level(void);
void test_ddraw_layout(void);
void test_ddraw_blit(void);
void test_ddraw_chain(void);
void test_ddraw_refresh(void);
void test_mixer_streams(void);
void test_dsound_rules(void);
void test_midi_song(void);
void test_fm_synth(void);
void test_file_path(void);
void test_console_screen(void);
void test_console_input(void);
void test_gui_text(void);
void test_gui_listbox(void);
void test_gui_tree(void);
void test_gui_dde(void);
void test_gui_combo(void);
void test_gui_caret(void);
void test_gui_defer(void);
void test_gui_draw_text(void);
void test_gui_scrollbar(void);

void test_device_map(void);
void test_card_memory(void);
void test_lfb(void);
void test_pe_resource(void);

void test_gui_ops(void);
void test_gui_window(void);
void test_gui_queue(void);
void test_gui_paint(void);
void test_gui_edge(void);
void test_gui_frame(void);
void test_gui_metrics(void);
void test_gui_region(void);
void test_gui_rgn(void);
void test_gui_input(void);
void test_gui_keyboard(void);
void test_gui_gdi(void);
void test_gui_mapping(void);
void test_gui_path(void);
void test_gui_menu(void);
void test_gui_text_store(void);
void test_gui_template(void);
void test_gui_dialog(void);
void test_input_gather(void);
void test_input_ring(void);
void test_ps2_keyboard(void);
void test_ps2_mouse(void);
void test_trap_frame(void);
void test_ldt_check(void);
void test_rtc_moment(void);
void test_executable(void);
void test_vm86(void);
void test_decode16(void);
void test_fault16(void);
void test_faultbox(void);
void test_vmhost_cpu(void);
void test_vmhost_segments(void);
void test_vmhost_protected(void);
void test_vmhost_command(void);
void test_vmhost_load(void);
void test_vmhost_dos(void);
void test_vmhost_memory(void);
void test_vmhost_pc(void);
void test_vmhost_machine(void);
void test_vmhost_video(void);
void test_vmhost_vga(void);
void test_vmhost_picture(void);
void test_vmhost_vesa(void);
void test_vmhost_planes(void);
void test_vmhost_glyphs(void);
void test_vmhost_pointer(void);
void test_vmhost_cmos(void);
void test_vmhost_adlib(void);
void test_vmhost_dma(void);
void test_vmhost_ring(void);
void test_vmhost_searches(void);
void test_vmhost_soundblaster(void);
void test_display_vbe(void);
void test_display_present(void);
void test_vmhost_keyboard(void);
void test_vmhost_mouse(void);
void test_vmhost_packet(void);
void test_vmhost_xms(void);
void test_vmhost_dpmi(void);
void test_vmhost_dpmi_dos(void);
void test_vmhost_dpmi_faults(void);
void test_vmhost_dpmi_memory(void);
void test_vmhost_dpmi_real(void);
void test_vmhost_appsinf(void);
void test_vmhost_pif(void);
void test_vmhost_process(void);
void test_w16_modules(void);
void test_w16_global(void);
void test_w16_local(void);
void test_w16_ne(void);
void test_w16_load(void);
void test_w16_task(void);
void test_w16_system(void);
void test_w16_lz(void);
void test_w16_entry(void);
void test_w16_float(void);
void test_w16_user(void);
void test_w16_res(void);
void test_w16_ne_resource(void);
void test_w16_handles(void);
void test_w16_proc(void);
void test_w16_msg(void);

void test_regions(void);
void test_address_space(void);

void test_pe(void);

void test_imports(void);

void test_codepage(void);

void test_exports(void);

void test_k32_registry(void);

void test_k32_image(void);

void test_user_access(void);

void test_handles(void);

void test_tls(void);

void test_char_device(void);
void test_kernel_log(void);
void test_component_elf(void);
void test_start_list(void);
void test_pci(void);
void test_net_queue(void);
void test_random_pool(void);
void test_tcpip_fibers(void);
void test_tcpip_heap(void);
void test_tcpip_locks(void);
void test_tcpip_log(void);
void test_tcpip_pools(void);
void test_tcpip_server(void);
void test_tcpip_card(void);
void test_tcpip_address(void);
void test_tcpip_names(void);
void test_rtl8139(void);
void test_rtl8139_ring(void);

void test_disk_image(void);
void test_fat_match(void);
void test_fat_partition(void);
void test_sharing(void);
void test_iso9660(void);
void test_device_names(void);
void test_disk_shape(void);
void test_volume_lock(void);
void test_net_link(void);
void test_socket_table(void);

void test_reloc(void);

void test_gfx_surface(void);
void test_gfx_draw(void);
void test_gfx_shape(void);
void test_gfx_bitmap(void);
void test_gfx_hash(void);
void test_gfx_text(void);
void test_gfx_font(void);
void test_gui_font(void);
void test_gfx_cursor(void);
void test_gfx_icon(void);

void test_gui_icon(void);
void test_gfx_scene(void);

void test_sha256(void);

#ifdef __cplusplus
}
#endif

#endif /* _HOST_TEST_H_ */
