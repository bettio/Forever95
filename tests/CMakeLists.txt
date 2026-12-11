# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# Scene A (kernel/test/gfx_scene.c) as the renderer draws it, 640x480, hashed
# as its PPM pixel data. The host tests and the guest are both held to it, and
# it changes only when the scene, the renderer or the font does; a new value
# is looked at before it goes in (ADR-070).
# Scene B, U02PAINT's window (ADR-074); inspected as a PNG before it was pinned.
set(FOREVER95_SCENE_MVP1_SHA256 "46c2191ffcf09df1838f2f06707b6d110b07a064141c315177e7f272d50731e3")
# Scenes C and D, two processes' windows overlapping and the lower one alone
# again, repainted (ADR-078); both inspected as PNGs before they were pinned.
set(FOREVER95_SCENE_MVP2_C_SHA256 "d7f05995d58d5f21d9350e417cbccca15c1198eda54225178f8559d6b2e55e02")
set(FOREVER95_SCENE_MVP2_D_SHA256 "bf7103c90850dd9f08ecb521ff43a7ca800b7c47130aadddd0620bd0d56277aa")
# Scene D after the upper process faulted: nothing handed the lower window the
# foreground back, so only its caption differs.
# gui.uncover's frame once b is hidden and a has the foreground back.
# The click scenes (TG25): U06BUTN after its button was clicked, U07BCMD
# after two clicks, and the lower of two processes' windows clicked to the
# front; the arrow is in each, where the host left it.
set(FOREVER95_SCENE_CLICK_BUTTON_SHA256 "ce1284a5fdeff842472c019c2ac628329604a83ff09c3b021087e8de913296ed")
set(FOREVER95_SCENE_CLICK_COUNT_SHA256 "361584952c3e1283cc0d172a73c92dd1098b8f68f502db4dbda1e4b936688a99")
set(FOREVER95_SCENE_CLICK_ACTIVATE_SHA256 "22fd0ca951f340a275eef59482c6f52e94cca5036a57a849521d82d0d755f443")
# The typed scene (TG26): U10KEY with "Hi!" typed into its title, and no
# cursor, since nothing moved the pointer.
set(FOREVER95_SCENE_TYPE_SHA256 "0073ab667f32f4c7ebb352b6058aa2ea1b22aa377728b0194d736679202b2ce2")
set(FOREVER95_SCENE_FOREIGN_WINDOW_SHA256 "bcde652643e92b51f2afcf4c465c4cf937c0410ff717a2d5fbd8238f0adae01e")
set(FOREVER95_SCENE_FOREIGN_MOVED_SHA256 "c17456c36123d991404adbbc7f138322a3de75cae1d0ed7b6a01c3c32499c087")
set(FOREVER95_SCENE_CONSOLE_GLYPHS_SHA256 "f00413016bf808ec4db63563ca00973f7dee8bb9b41aae14cbb608a0940ec2fc")
set(FOREVER95_SCENE_CONSOLE_TYPED_SHA256 "031631cdc9eb39d6ba41ccb0fa9ed345c341008318665206d50245e88a8e9f0f")
set(FOREVER95_SCENE_CONSOLE_MENU_SHA256 "2b22bcdd1209515953ec877e8c76d0edd827321e901c5e0da0e2ae43c1d54f69")
set(FOREVER95_SCENE_UNCOVER_SHA256 "edf10db8cdefd594578c3e3ae4f9ff4d8c1620366edaaf07ba4e04e03aed96c3")
set(FOREVER95_SCENE_MVP2_FAULT_D_SHA256 "91d9e3d061b945da0ae4bb3f8340b9582ffbf7782b2106e9176965c5220f2ee6")
# The G programs' frames (ADR-092), one each; all inspected as PNGs before
# they were pinned.
# The form (ADR-097, ADR-098): U11FORM with "World" typed and Enter pressed,
# inspected as a PNG before it was pinned.
# The window scenes (ADR-095, ADR-096): U02PAINT dragged, sized, maximized,
# and maximized and restored, U01EMPTY's close box let go of elsewhere; each
# inspected as a PNG before it was pinned.
# Every scene but A was pinned again when captions gained Windows 95's icon
# and buttons (ADR-094), each looked at again first. The dialog's, CALC's and
# Notepad's were pinned again when a caption began to show its class's small
# icon (ADR-149): CALC's and Notepad's are their own, pixel for pixel as
# Windows 95 drew them in B0 run 3's shots; every other scene's window has no
# icon, and its logo's picture is the one captions showed before. The sized
# window's and Notepad's wrapped text's were pinned again when the cursor took
# the shapes Windows 95 gives it (ADR-150): the pointer left on the corner
# shows the diagonal size arrow, and over the text the I-beam.
# The dialog (ADR-104): Q18RES's template dialog as first shown, with its
# menu bar, check boxes and radio buttons, inspected as a PNG before it was
# pinned.
set(FOREVER95_SCENE_DIALOG_SHA256 "cff49c77044dd9fc0cdb1dcb4a217bdd98cf1400f7e6246f692dc6aa4f6d1698")
# Q32SBAR's window with its scroll bar controls as it first waits, and the
# three kinds of combo box with a list down and a field focused, each looked
# at as a PNG before it was pinned.
set(FOREVER95_SCENE_SCROLLBAR_SHA256 "bd02189e5ab903ff2e62a0f5135f3eccfb7e37ffa0071ef4bb151b5cdb9bcab6")
set(FOREVER95_SCENE_COMBO_SHA256 "43e1aed9aa79c18e1054b1bf926d313ee9e7e4dce4a8a4b2d94133fe58fa0e34")
# The owner-drawn controls and the static kinds, looked at as a PNG before it
# was pinned.
set(FOREVER95_SCENE_OWNER_DRAW_SHA256 "57c0f53471ee9e47edb2e3c37ce8b769e0e305c687297a87d5f3cd2b6113082c")
set(FOREVER95_SCENE_TOOL_WINDOW_SHA256 "ab425168e05feaafae80cd23bc31ea6edb6f07f15931fb3404ea802336f31597")
# ShellAboutA's box over its owner, looked at as a PNG before it was pinned.
set(FOREVER95_SCENE_ABOUT_BOX_SHA256 "5119d65e75fc2b3fd28aecd9f17cec30fa6d640e8a1998000f593f49aa539a64")
set(FOREVER95_SCENE_BROWSE_BOX_SHA256 "676a99386577e9e24a5dda84941e9082f75fb84b6bfbaba6c5dc9dd1b52b0776")
# A window sized by the size box between its child's bars, looked at as a PNG
# before it was pinned.
set(FOREVER95_SCENE_GRIP_SHA256 "b4e2f3e1797cc639673afeba61e11797478366efe234545610692c5f4f0c900a")
set(FOREVER95_SCENE_GDI_G01LINE_SHA256 "551244f1fe352f4958775ed84116dfcccf812fe65d52289073b58d497d20cb1d")
set(FOREVER95_SCENE_GDI_G02RECT_SHA256 "f8a2191cc41d78d23b903f932ad64a1e71b1013ee44a2f9ebf3d267fa8dd4478")
set(FOREVER95_SCENE_GDI_G03ELPS_SHA256 "38c49970a290050a54a09311c9ce6914096a9a6269c0ec5feac8ffa76ac902f4")
set(FOREVER95_SCENE_GDI_G04TEXT_SHA256 "907f99de5199e561483e071a4eb67f48a25b6a757ed06775aff7e7bfd8a42d2c")
set(FOREVER95_SCENE_GDI_G05PEN_SHA256 "0d7802e47aff8bd9de16647b95f3ff97596b611c6c15deb209a32e04f7ac3dac")
set(FOREVER95_SCENE_GDI_G06BRSH_SHA256 "f191ee1fcc40dccb929c838f1d78f1b2231a4d05061aac1e07e90c0649911429")
set(FOREVER95_SCENE_GDI_G08TCOL_SHA256 "b96ce6324907274a3490c3a6746a381846deb6f746d460b54571b74c4303f14b")
set(FOREVER95_SCENE_GDI_G15OBJ_SHA256 "843e2fc34bdbfdb4de3fa6ce4a50e26bea4dcbd8f56fd185dd4fc637146a6466")
set(FOREVER95_SCENE_DRAG_SHA256 "327f4918a06ea777932b298bdcfdecbea334096ff98192db9054bc76d70a2214")
set(FOREVER95_SCENE_SIZE_SHA256 "27d2af9434f807e521ecb00934295e7d2bcaba91d0d57c33a097017ef5eabb3e")
set(FOREVER95_SCENE_CLOSE_MISS_SHA256 "77699d98b9cb76a25f9bed8602a034db827ba35bdf68ef2316b3f28aaa15f352")
set(FOREVER95_SCENE_MAXIMIZE_SHA256 "20c811e3408ae574313736fed2a3d30d75c67ce2903ced9980d6abea589003cc")
set(FOREVER95_SCENE_RESTORE_SHA256 "91baf39d5eee86e70bd300a0d0798ab05a2c74de777e848f7cf18ce7b365c2d8")
set(FOREVER95_SCENE_FORM_SHA256 "886dbb41c4794f2a9064a3d6b2bb24ed6085cb8c9cc8a4caf69488ff79164748")
set(FOREVER95_SCENE_CURSOR_DESKTOP_SHA256 "fc33d4b3889945cb7e837a229fd9aabf93e1ad9c709c68154b6fb2c2029923dd")
set(FOREVER95_SCENE_CURSOR_KEY_SHA256 "08e76d74b50ca35748d30616a0c29e5bc2e49b5c9cc92f5b60d1848e34fc786a")
set(FOREVER95_SCENE_CURSOR_KEY_MOVE_SHA256 "7e0b08c358ab7f0c14a1db0d7d6d29123d4386f469b541ee0dfea001e8b539b7")
set(FOREVER95_SCENE_CURSOR_KEY_SIZE_SHA256 "f0bb57c308b8b5a0c0a081bf88cf76db70a2debaa2fbee6a9f423185d60ccf0f")
set(FOREVER95_SCENE_PRIMITIVES_SHA256 "08583b724efc2faaff83d4e844e9a7d12dac282fba826136bed0d742c6e88cbd")
# A local build with Windows 95's own fonts draws every other scene's text in
# them, so those scenes are not held to these values there (QemuTest.cmake).
if(FOREVER95_WIN95_FONTS)
    set(FOREVER95_SCENES_UNPINNED ON)
endif()

# Host-native tests cover the parts of the kernel that are pure functions over
# a buffer, giving fast feedback without booting anything.
find_program(FOREVER95_HOST_CC NAMES cc gcc clang)

if(FOREVER95_HOST_CC)
    set(host_test_binary "${CMAKE_BINARY_DIR}/tests/host_tests_runner")
    set(host_test_sources
        "${CMAKE_SOURCE_DIR}/tests/host/host_test.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_main.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_libk.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_boot_info.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_boot_objects.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_phys.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_frames.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_vm.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_user_access.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_kernel_stacks.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_regions.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_address_space.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_pe.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_imports.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_handles.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_tls.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_threads.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_process_pool.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_run_queue.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_wait_queue.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_object_pool.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_shared_objects.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_shared_views.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_atoms.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_registry.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_heap.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_char_device.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_kernel_log.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_reloc.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_codepage.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_exports.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_pe_resource.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_k32_registry.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_k32_image.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gfx_surface.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gfx_draw.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_sha256.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gfx_hash.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gfx_text.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gfx_font.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gfx_scene.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_device_map.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_lfb.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_ops.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_window.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_arrange.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_queue.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_paint.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_frame.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_metrics.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_region.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_rgn.c"
        "${CMAKE_SOURCE_DIR}/kernel/libk/string.c"
        "${CMAKE_SOURCE_DIR}/kernel/libk/sha256.c"
        "${CMAKE_SOURCE_DIR}/kernel/boot/boot_info.c"
        "${CMAKE_SOURCE_DIR}/kernel/boot/boot_objects.c"
        "${CMAKE_SOURCE_DIR}/kernel/mm/address_space.c"
        "${CMAKE_SOURCE_DIR}/kernel/mm/device_map.c"
        "${CMAKE_SOURCE_DIR}/kernel/mm/frames.c"
        "${CMAKE_SOURCE_DIR}/kernel/mm/kernel_stacks.c"
        "${CMAKE_SOURCE_DIR}/kernel/mm/phys.c"
        "${CMAKE_SOURCE_DIR}/kernel/mm/physmap.c"
        "${CMAKE_SOURCE_DIR}/kernel/mm/range.c"
        "${CMAKE_SOURCE_DIR}/kernel/mm/regions.c"
        "${CMAKE_SOURCE_DIR}/kernel/mm/vm.c"
        "${CMAKE_SOURCE_DIR}/kernel/mm/user_access.c"
        "${CMAKE_SOURCE_DIR}/kernel/pe/validate.c"
        "${CMAKE_SOURCE_DIR}/kernel/pe/classify.c"
        "${CMAKE_SOURCE_DIR}/kernel/pe/imports.c"
        "${CMAKE_SOURCE_DIR}/kernel/pe/map.c"
        "${CMAKE_SOURCE_DIR}/kernel/pe/reloc.c"
        "${CMAKE_SOURCE_DIR}/kernel/pe/exports.c"
        "${CMAKE_SOURCE_DIR}/kernel/pe/resource.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/handles.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/tls.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/k32_registry.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/k32_image.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/sysdll_image.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/user32/user32_registry.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/gdi32/gdi32_registry.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/shell32/shell32_registry.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/advapi32/advapi32_registry.c"
        "${CMAKE_SOURCE_DIR}/programs/comdlg32/file_title.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_file_title.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/file_path.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_file_path.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/shell32/path_compact.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_path_compact.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/kernel32/format_message.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_format_message.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/console_screen.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/console_input.c"
        "${CMAKE_SOURCE_DIR}/tests/host/console_trace.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_console_screen.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_console_input.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/thread_pool.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/process_pool.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/run_queue.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/wait_queue.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/object_pool.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/shared_objects.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/shared_views.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/atoms.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/registry.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/heap.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/global_memory.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/codepage.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/profile.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_profile.c"
        "${CMAKE_SOURCE_DIR}/programs/init/hive.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_hive.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/calendar.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_calendar.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/muldiv.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_muldiv.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/locale.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_locale.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/sort.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_sort.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/wsprintf.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_wsprintf.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_atom.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_atom.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_prop.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_hook.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_hook.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_prop.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_clipboard.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_clipboard.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_text.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_text.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_listbox.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_listbox.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_tree.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_tree.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_dde.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_dde.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_combo.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_combo.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_font.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_font.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_caret.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_caret.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_defer.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_defer.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_draw_text.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_draw_text.c"
        "${CMAKE_SOURCE_DIR}/kernel/io/char_device.c"
        "${CMAKE_SOURCE_DIR}/kernel/io/kernel_log.c"
        "${CMAKE_SOURCE_DIR}/kernel/component/component_elf.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_component_elf.c"
        "${CMAKE_SOURCE_DIR}/kernel/component/start_list.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_start_list.c"
        "${CMAKE_SOURCE_DIR}/components/ramdisk/disk_image.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_disk_image.c"
        "${CMAKE_SOURCE_DIR}/components/fat/match.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_fat_match.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/device_names.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_device_names.c"
        "${CMAKE_SOURCE_DIR}/kernel/gfx/surface.c"
        "${CMAKE_SOURCE_DIR}/kernel/gfx/draw.c"
        "${CMAKE_SOURCE_DIR}/kernel/gfx/shape.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gfx_shape.c"
        "${CMAKE_SOURCE_DIR}/kernel/gfx/bitmap.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_obm.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gfx_bitmap.c"
        "${CMAKE_SOURCE_DIR}/kernel/gfx/hash.c"
        "${CMAKE_SOURCE_DIR}/kernel/gfx/font.c"
        "${CMAKE_SOURCE_DIR}/kernel/gfx/text.c"
        "${CMAKE_SOURCE_DIR}/kernel/gfx/cursor.c"
        "${CMAKE_SOURCE_DIR}/kernel/gfx/icon.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gfx_icon.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gfx_cursor.c"
        "${CMAKE_SOURCE_DIR}/kernel/test/gfx_scene.c"
        "${CMAKE_SOURCE_DIR}/kernel/display/lfb.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_ops.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_class.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_frame.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_metrics.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_region.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_rgn.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_window.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_text_store.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_text_store.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_arrange.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_queue.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_paint.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_edge.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_edge.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_dc.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_gdi.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_menu.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_menu_cascade.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_dialog.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_dialog.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_resource.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_icon.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_icon.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_scrollbar.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_scrollbar.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_menu.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_menu_cascade.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_shell_hook.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_shell_hook.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_switch.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_switch.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/shell32/recycle.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_recycle.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/change_watch.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_change_watch.c"
        "${CMAKE_SOURCE_DIR}/programs/views/icon_layout.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_icon_layout.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/shell32/link_read.c"
        "${CMAKE_SOURCE_DIR}/programs/shell/folder_text.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_folder_text.c"
        "${CMAKE_SOURCE_DIR}/programs/shell/progman_parse.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_progman_parse.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/shell32/idlist.c"
        "${CMAKE_SOURCE_DIR}/kernel/win32/shell32/link_write.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_shell_link.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_gdi.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_input.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_input.c"
        "${CMAKE_SOURCE_DIR}/kernel/gui/gui_keyboard.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_gui_keyboard.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_input_ring.c"
        "${CMAKE_SOURCE_DIR}/kernel/input/input_ring.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_ps2_keyboard.c"
        "${CMAKE_SOURCE_DIR}/kernel/input/ps2_keyboard.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_ps2_mouse.c"
        "${CMAKE_SOURCE_DIR}/kernel/input/ps2_mouse.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_trap_frame.c"
        "${CMAKE_SOURCE_DIR}/kernel/arch/i386/ldt_check.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_ldt_check.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_executable.c"
        "${CMAKE_SOURCE_DIR}/kernel/arch/i386/vm86/decode.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_vm86.c"
        "${CMAKE_SOURCE_DIR}/programs/vmhost/cpu.c"
        "${CMAKE_SOURCE_DIR}/programs/vmhost/segments.c"
        "${CMAKE_SOURCE_DIR}/tests/host/vmhost_fake.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_vmhost_cpu.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_vmhost_segments.c"
        "${CMAKE_SOURCE_DIR}/programs/vmhost/command.c"
        "${CMAKE_SOURCE_DIR}/programs/vmhost/load.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_vmhost_command.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_vmhost_load.c"
        "${CMAKE_SOURCE_DIR}/programs/vmhost/services.c"
        "${CMAKE_SOURCE_DIR}/programs/vmhost/dos_files.c"
        "${CMAKE_SOURCE_DIR}/programs/vmhost/dos_dirs.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_vmhost_dos.c"
        "${CMAKE_SOURCE_DIR}/programs/vmhost/dos_memory.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_vmhost_memory.c"
        "${CMAKE_SOURCE_DIR}/programs/vmhost/pc.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_vmhost_pc.c"
        "${CMAKE_SOURCE_DIR}/programs/vmhost/machine.c"
        "${CMAKE_SOURCE_DIR}/programs/vmhost/bios.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_vmhost_machine.c"
        "${CMAKE_SOURCE_DIR}/programs/vmhost/video.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_vmhost_video.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/w16_modules.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/registries.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/kernel16.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/user16.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/heap16.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/file16.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/string16.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/module16.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/exec16.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/catch16.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/sel16.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/keyboard16.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/res16.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/format16.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/instance16.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_w16_modules.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/global.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_w16_global.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/local.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_w16_local.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/ne.c"
        "${CMAKE_SOURCE_DIR}/tests/host/w16_ne_image.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_w16_ne.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/load16.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_w16_load.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/task.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_w16_task.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/entry.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_w16_entry.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_w16_user.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/iconres.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/template16.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_w16_res.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/handles16.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/widen16.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_w16_handles.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/proc16.c"
        "${CMAKE_SOURCE_DIR}/programs/w16host/msg16.c"
        "${CMAKE_SOURCE_DIR}/tests/host/w16_weak_handlers.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_w16_proc.c"
        "${CMAKE_SOURCE_DIR}/tests/host/test_w16_msg.c")

    set(host_test_suites libk boot_info boot_objects phys frames vm user_access kernel_stacks regions address_space pe imports handles tls threads process_pool run_queue wait_queue object_pool shared_objects shared_views atoms registry heap global_memory profile hive calendar muldiv locale sort wsprintf gui_atom gui_prop gui_hook gui_clipboard gui_text gui_listbox gui_tree gui_dde gui_combo gui_font gui_caret gui_defer gui_draw_text file_title file_path path_compact format_message console_screen console_input char_device kernel_log component_elf start_list disk_image fat_match device_names reloc codepage exports pe_resource k32_registry k32_image gfx_surface gfx_draw gfx_shape gfx_bitmap sha256 gfx_hash gfx_text gfx_font gfx_cursor gfx_icon gui_icon gfx_scene device_map lfb gui_ops gui_window gui_arrange gui_queue gui_paint gui_edge gui_frame gui_metrics gui_scrollbar gui_region gui_rgn gui_input gui_keyboard gui_gdi gui_menu gui_menu_cascade gui_text_store gui_shell_hook gui_switch icon_layout shell_link change_watch recycle folder_text progman_parse gui_dialog input_ring ps2_keyboard ps2_mouse trap_frame ldt_check executable vm86 vmhost_cpu vmhost_segments vmhost_command vmhost_load vmhost_dos vmhost_memory vmhost_pc vmhost_machine vmhost_video w16_modules w16_global w16_local w16_ne w16_load w16_task w16_entry w16_user w16_res w16_handles w16_proc w16_msg)

    # The sources are compiled in one command with no dependency file, so the
    # headers they include are listed too, or a changed constant would leave
    # a stale runner passing.
    # host.k32_registry reads the fixture .def files, so they are inputs too.
    file(GLOB host_test_defs CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/tests/fixtures/kernel32*.def")

    file(GLOB_RECURSE host_test_headers CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/kernel/*.h"
        "${CMAKE_SOURCE_DIR}/components/include/forever95/*.h"
        "${CMAKE_SOURCE_DIR}/components/fat/match.h"
        "${CMAKE_SOURCE_DIR}/programs/init/hive.h"
        "${CMAKE_SOURCE_DIR}/programs/views/icon_layout.h"
        "${CMAKE_SOURCE_DIR}/programs/comdlg32/file_title.h"
        "${CMAKE_SOURCE_DIR}/programs/shell/link.h"
        "${CMAKE_SOURCE_DIR}/programs/shell/folder_text.h"
        "${CMAKE_SOURCE_DIR}/programs/shell/progman_parse.h"
        "${CMAKE_SOURCE_DIR}/programs/vmhost/include/*.h"
        "${CMAKE_SOURCE_DIR}/programs/w16host/include/*.h"
        "${CMAKE_SOURCE_DIR}/tests/host/*.h")

    # Which strikes the font table holds: the committed ones, or Windows 95's
    # own in a local assets build.
    set(host_font_define "-DFOREVER95_WIN95_FONTS=0")
    if(FOREVER95_WIN95_FONTS)
        set(host_font_define "-DFOREVER95_WIN95_FONTS=1")
    endif()
    # And whose icons and cursors.
    set(host_icon_define "-DFOREVER95_WIN95_ICONS=0")
    if(FOREVER95_WIN95_ASSETS)
        set(host_icon_define "-DFOREVER95_WIN95_ICONS=1")
    endif()

    add_custom_command(
        OUTPUT "${host_test_binary}"
        COMMAND "${FOREVER95_HOST_CC}" -std=c11 -Wall -Wextra -g
                "${host_font_define}"
                "${host_icon_define}"
                "-DFOREVER95_FIXTURE_DIR=${CMAKE_SOURCE_DIR}/tests/fixtures"
                "-DFOREVER95_W95T_RESULTS=${CMAKE_SOURCE_DIR}/w95tests/REF/OSR2/RESULTS/AUTO"
                "-DFOREVER95_LOCAL_DIR=${CMAKE_SOURCE_DIR}/local"
                "-DFOREVER95_SCENE_PRIMITIVES_SHA256=\"${FOREVER95_SCENE_PRIMITIVES_SHA256}\""
                -I "${CMAKE_SOURCE_DIR}/kernel/libk"
                -I "${CMAKE_SOURCE_DIR}/kernel/boot"
                -I "${CMAKE_SOURCE_DIR}/kernel/mm"
                -I "${CMAKE_SOURCE_DIR}/kernel/pe"
                -I "${CMAKE_SOURCE_DIR}/kernel/win32"
                -I "${CMAKE_SOURCE_DIR}/kernel/win32/user32"
                -I "${CMAKE_SOURCE_DIR}/kernel/win32/gdi32"
                -I "${CMAKE_SOURCE_DIR}/kernel/win32/shell32"
                -I "${CMAKE_SOURCE_DIR}/programs/comdlg32"
                -I "${CMAKE_SOURCE_DIR}/kernel/win32/advapi32"
                -I "${CMAKE_SOURCE_DIR}/kernel/io"
                -I "${CMAKE_SOURCE_DIR}/kernel/component"
                -I "${CMAKE_SOURCE_DIR}/components/include/forever95"
                -I "${CMAKE_SOURCE_DIR}/components/include"
                -I "${CMAKE_SOURCE_DIR}/programs/init"
                -I "${CMAKE_SOURCE_DIR}/programs/views"
                -I "${CMAKE_SOURCE_DIR}/programs/shell"
                -I "${CMAKE_SOURCE_DIR}/programs/vmhost/include"
                -I "${CMAKE_SOURCE_DIR}/programs/w16host/include"
                -I "${CMAKE_SOURCE_DIR}/kernel/arch/i386"
                -I "${CMAKE_SOURCE_DIR}/kernel/arch/i386/vm86"
                -I "${CMAKE_SOURCE_DIR}/kernel/gfx"
                -I "${FOREVER95_GENERATED_DIR}"
                -I "${CMAKE_SOURCE_DIR}/kernel/test"
                -I "${CMAKE_SOURCE_DIR}/kernel/display"
                -I "${CMAKE_SOURCE_DIR}/kernel/gui"
                -I "${CMAKE_SOURCE_DIR}/kernel/input"
                -I "${CMAKE_SOURCE_DIR}/components/fat"
                -o "${host_test_binary}" ${host_test_sources}
        DEPENDS ${host_test_sources} ${host_test_headers} ${host_test_defs}
                "${FOREVER95_FONT_INC}" "${FOREVER95_ICONS_INC}" "${FOREVER95_W16_MODULE_DATA}"
        COMMENT "Building host-native unit tests"
        VERBATIM)

    add_custom_target(host_tests ALL DEPENDS "${host_test_binary}")
    add_dependencies(host_tests gfx_font gfx_icons w16_module_data)

    # One CTest entry per suite, so a failure names the subject that broke
    # rather than collapsing every suite into a single verdict.
    foreach(suite IN LISTS host_test_suites)
        add_test(NAME host.${suite} COMMAND "${host_test_binary}" "${suite}")
        set_tests_properties(host.${suite} PROPERTIES LABELS "host")
    endforeach()
else()
    message(STATUS "no host C compiler found, host-native tests disabled")
endif()

# Module discovery does not look inside the file, so these stand in for a real
# Windows executable until the PE loader needs one.
set(FOREVER95_MODULE_PROBE "${CMAKE_BINARY_DIR}/tests/fixtures/module_probe.bin")
set(FOREVER95_MODULE_EMPTY "${CMAKE_BINARY_DIR}/tests/fixtures/module_empty.bin")
file(WRITE "${FOREVER95_MODULE_PROBE}" "Forever95 module discovery probe\n")
file(WRITE "${FOREVER95_MODULE_EMPTY}" "")

# Standard input is written here rather than kept as a file in the tree, so the
# exact bytes are on the page and nothing can add a newline to them.
set(FOREVER95_INPUT_ECHO "${CMAKE_BINARY_DIR}/tests/input/echo.txt")
file(WRITE "${FOREVER95_INPUT_ECHO}" "abc")

# The expected output carries the CR the program wrote, which is the proof that
# nothing on the way to the log rewrites line endings.
string(ASCII 13 FOREVER95_CR)
string(ASCII 10 FOREVER95_LF)
set(FOREVER95_BACKSLASH "\\")

forever95_add_qemu_test(
    NAME boot.serial
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "boot"
    EXPECT
        "TEST_BEGIN: boot.serial"
        "BOOT: entered"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

forever95_add_qemu_test(
    NAME boot.machine_state
    ALSO_CPU 486
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "boot"
    EXPECT
        "CHECK: gdt PASS"
        "CHECK: gdt_prabi PASS"
        "CHECK: idt PASS"
        "CHECK: pic PASS"
        "CHECK: x87_present PASS"
        "CHECK: stack PASS"
        "CHECK: kernel_space PASS"
        "PAGING: enabled cr3="
        "CHECK: paging PASS"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

# Dispatching a deliberate breakpoint is the only way to show the IDT is wired
# up, without making exceptions part of a normal boot. The frame it arrives
# with is the canonical trap frame (PRABI-1 section 6).
forever95_add_qemu_test(
    NAME boot.exception
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "boot"
    EXPECT
        "CHECK: idt_dispatch PASS"
        "CHECK: trap_frame_segments PASS"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

# An unexpected fault must be reported in the documented format and end the
# run, rather than hanging or being silently swallowed.
forever95_add_qemu_test(
    NAME boot.fault
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "boot;negative"
    EXPECT_FAILURE
    EXPECT
        "CPU_EXCEPTION: #UD"
        "ERROR_CODE: 00000000"
    REJECT
        "TEST_RESULT: PASS")

# The IRQ registry, driven by software interrupts to line 5, which no device
# uses (ADR-079). An unregistered line, opened first, is masked before the
# fault is reported.
forever95_add_qemu_test(
    NAME irq.dispatch
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "boot;irq"
    ALSO_CPU 486
    EXPECT
        "CHECK: irq_register PASS"
        "CHECK: irq_register_taken PASS"
        "CHECK: irq_register_bad_line PASS"
        "CHECK: irq_register_keeps_mask PASS"
        "CHECK: irq_timer_registered PASS"
        "CHECK: irq_handler_called PASS"
        "CHECK: irq_handler_arguments PASS"
        "CHECK: irq_unmask_cascade PASS"
        "CHECK: irq_mask PASS"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:"
        "FAIL")

forever95_add_qemu_test(
    NAME irq.unregistered
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "boot;irq;negative"
    EXPECT_FAILURE
    EXPECT
        "CPU_EXCEPTION: #IRQ"
        "IRQ_LINE: 5 masked=1 open="
    REJECT
        "TEST_RESULT: PASS")

# Ticks are no longer lost during long kernel work (ADR-079): a second of
# work, timed by the RTC, sees none with interrupts off and about a hundred
# in an interruptible section, and none of them is a preemption of the kernel.
forever95_add_qemu_test(
    NAME timer.kernel_work
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "sched;irq"
    ALSO_CPU 486
    EXPECT
        "CHECK: kernel_work_rtc PASS"
        "CHECK: kernel_work_ticks_lost_when_closed PASS"
        "CHECK: kernel_work_ticks_kept_when_open PASS"
        "CHECK: kernel_work_window_ticks PASS"
        "CHECK: kernel_work_kernel_ticks PASS"
        "CHECK: kernel_work_closed_again PASS"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:"
        "FAIL")

forever95_add_qemu_test(
    NAME boot.module
    LABELS "boot"
    APP "${FOREVER95_MODULE_PROBE}"
    EXPECT
        "CHECK: memory_map PASS"
        "MODULE_COUNT: 1"
        "MODULE_NAME: APP.EXE"
        "CHECK: app_module_found PASS"
        "CHECK: app_module_nonempty PASS"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

# The physical range manager has to agree with both boot paths: through GRUB
# every bootloader structure sits below 1 MiB and is outside managed memory,
# while QEMU's own loader puts the module table above 1 MiB behind the kernel.
forever95_add_qemu_test(
    NAME mm.phys
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "mm"
    EXPECT
        "TEST_BEGIN: mm.phys"
        "CHECK: physical_memory PASS"
        "CHECK: kernel_reserved PASS"
        "CHECK: object_reserved PASS"
        "CHECK: module_released PASS"
        "CHECK: allocator_region PASS"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

forever95_add_qemu_test(
    NAME mm.paging
    ALSO_CPU 486
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "mm"
    EXPECT
        "CHECK: paging_enabled PASS"
        "CHECK: frames_allocated PASS"
        "CHECK: physmap_rw PASS"
        "CHECK: page_maps_frame PASS"
        "CHECK: tlb_reload PASS"
        "CHECK: no_ram_identity PASS"
        "CHECK: null_unmapped PASS"
        "CHECK: kernel_supervisor PASS"
        "CHECK: physmap_supervisor PASS"
        "CHECK: system_arena_supervisor PASS"
        "CHECK: frames_returned PASS"
        "CHECK: k32_image_valid PASS"
        "CHECK: k32_thunks_decode PASS"
        "CHECK: system_dll_arena PASS"
        "CHECK: spaces_created PASS"
        "CHECK: kernel_entries_shared PASS"
        "CHECK: k32_image_shared PASS"
        "CHECK: space_isolation PASS"
        "CHECK: user_below_arena_refused PASS"
        "CHECK: private_frames_returned PASS"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

# With paging on, the kernel touching memory that is not mapped must stop the
# run with a report that says where and why: a read of page 0, and a write to
# the reserved kernel space above the direct map.
forever95_add_qemu_test(
    NAME mm.page_fault_null
    ALSO_CPU 486
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "mm;negative"
    EXPECT_FAILURE
    EXPECT
        "CHECK: paging PASS"
        "CPU_EXCEPTION: #PF"
        "ERROR_CODE: 00000000"
        "CR2: 00000000"
        "PAGE_FAULT: cr2=00000000 access=read present=0 cpl=0 region=null"
    REJECT
        "TEST_RESULT: PASS")

forever95_add_qemu_test(
    NAME mm.page_fault_reserved
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "mm;negative"
    EXPECT_FAILURE
    EXPECT
        "CHECK: paging PASS"
        "CPU_EXCEPTION: #PF"
        "ERROR_CODE: 00000002"
        "CR2: F0000000"
        "PAGE_FAULT: cr2=F0000000 access=write present=0 cpl=0 region=reserved"
    REJECT
        "TEST_RESULT: PASS")

# Slot 0's stack is mapped and written at both ends, then the word below it is
# touched: the guard page has to fault and be named as the kernel stack window.
forever95_add_qemu_test(
    NAME mm.kstack_guard
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "mm;negative"
    EXPECT_FAILURE
    EXPECT
        "CHECK: kernel_space PASS"
        "CHECK: kernel_stack_mapped PASS"
        "CHECK: kernel_stack_writable PASS"
        "CPU_EXCEPTION: #PF"
        "CR2: E0000FFC"
        "PAGE_FAULT: cr2=E0000FFC access=write present=0 cpl=0 region=kstack"
    REJECT
        "TEST_RESULT: PASS")

# One switch onto a fresh kernel stack and back. The callee-saved registers
# and the stack pointer have to come back exactly, and the stack's frames are
# given back afterwards.
forever95_add_qemu_test(
    NAME thread.context_switch
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "thread"
    ALSO_CPU 486
    EXPECT
        "CHECK: context_switch_entered PASS"
        "CHECK: context_switch_roundtrip PASS"
        "CHECK: kernel_stack_returned PASS"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

# 1 GiB, of which SeaBIOS reserves the top 128 KiB, so 512 MiB less 128 KiB
# of available RAM lies above the cap.
forever95_add_qemu_test(
    NAME mm.ram_cap
    APP "${FOREVER95_MODULE_PROBE}"
    MEMORY 1024
    LABELS "mm"
    EXPECT
        "CHECK: physical_memory PASS"
        "RAM_IGNORED: kib=524160"
        "CHECK: ram_capped PASS"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

# 0x10000000 is where every VC++ 2.0 DLL is linked, and at 512 MiB it is RAM.
# DLLs are placed by virtual address now and need no such thing (ADR-054);
# this is only the physical allocator's high end.
forever95_add_qemu_test(
    NAME mm.phys_high
    APP "${FOREVER95_MODULE_PROBE}"
    MEMORY 512
    LABELS "mm"
    EXPECT
        "CHECK: physical_memory PASS"
        "CHECK: allocator_region PASS"
        "CHECK: dll_base_available PASS"
        "CHECK: highest_fit_above_dll_base PASS"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

# Stand-in library files: the boot tests only count and name modules, so what
# is in them does not matter. With the program, 127 of them fill the table
# exactly, and one more must stop the boot rather than vanish (ADR-042,
# ADR-048).
set(module_filler "")
foreach(i RANGE 1 128)
    string(LENGTH "${i}" digits)
    if(digits EQUAL 1)
        set(i "00${i}")
    elseif(digits EQUAL 2)
        set(i "0${i}")
    endif()
    set(filler "${CMAKE_BINARY_DIR}/tests/modules/LIB${i}.DLL")
    file(WRITE "${filler}" "Forever95 module filler ${i}\n")
    list(APPEND module_filler "${filler}")
endforeach()
list(SUBLIST module_filler 0 127 module_filler_fits)
list(SUBLIST module_filler 0 2 module_filler_two)

forever95_add_qemu_test(
    NAME boot.many_modules
    APP "${FOREVER95_MODULE_PROBE}"
    LIBRARIES ${module_filler_fits}
    LABELS "boot"
    EXPECT
        "MODULE_COUNT: 128"
        "MODULE_NAME: APP.EXE"
        "CHECK: objects_reserved PASS"
        "CHECK: modules_released PASS"
        "CHECK: last_module_named PASS"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

# A GUI boot also brings COMDLG32.DLL as the built-in library, apart from the
# four modules counted (ADR-252).
set(boot_objects_builtin "")
if(FOREVER95_GUI)
    set(boot_objects_builtin "CHECK: builtin_catalogued PASS")
endif()
forever95_add_qemu_test(
    NAME boot.objects
    APP "${FOREVER95_MODULE_PROBE}"
    INPUT "${FOREVER95_MODULE_PROBE}"
    LIBRARIES ${module_filler_two}
    LABELS "boot"
    EXPECT
        "MODULE_COUNT: 4"
        "CHECK: boot_objects PASS"
        "CHECK: objects_catalogued PASS"
        "CHECK: objects_reserved PASS"
        "CHECK: objects_disjoint PASS"
        "CHECK: modules_released PASS"
        "CHECK: object_lookup PASS"
        "CHECK: boot_objects_intact PASS"
        ${boot_objects_builtin}
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

forever95_add_qemu_test(
    NAME boot.too_many_modules
    APP "${FOREVER95_MODULE_PROBE}"
    LIBRARIES ${module_filler}
    LABELS "boot;negative"
    EXPECT_FAILURE
    EXPECT
        "PANIC: more boot modules than the kernel can hold"
    REJECT
        "MODULE_COUNT:"
        "CPU_EXCEPTION:")

forever95_add_qemu_test(
    NAME boot.module_missing
    LABELS "boot;negative"
    EXPECT_FAILURE
    EXPECT
        "MODULE_COUNT: 0"
        "CHECK: app_module_found FAIL"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

forever95_add_qemu_test(
    NAME boot.module_empty
    LABELS "boot;negative"
    APP "${FOREVER95_MODULE_EMPTY}"
    EXPECT_FAILURE
    EXPECT
        "CHECK: app_module_nonempty FAIL"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

forever95_add_qemu_test(
    NAME boot.input_module
    LABELS "boot"
    APP "${FOREVER95_MODULE_PROBE}"
    INPUT "${FOREVER95_INPUT_ECHO}"
    EXPECT
        "MODULE_COUNT: 2"
        "MODULE_NAME: APP.EXE"
        "CHECK: app_module_found PASS"
        "CHECK: input_module_found PASS"
        "DEBUG: input_length=3"
        "CHECK: input_catalogued PASS"
        "CHECK: input_module_released PASS"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

# The thread block is reached only through FS, so the checks read it back that
# way: assigning to the structure would prove nothing about the descriptor. It
# belongs to a primary thread object now, in a user page of the program's own
# arena (ADR-056).
forever95_add_qemu_test(
    NAME win32.thread
    APP "${FOREVER95_MODULE_PROBE}"
    LABELS "win32;thread"
    EXPECT
        "TEST_BEGIN: win32.thread"
        "CHECK: app_stack PASS"
        "CHECK: thread_primary PASS"
        "DEBUG: thread_block=7FFE0000"
        "CHECK: tib_in_arena PASS"
        "CHECK: tss_esp0_current PASS"
        "CHECK: seh_chain_head PASS"
        "CHECK: thread_stack_bounds PASS"
        "CHECK: thread_last_error PASS"
        "CHECK: last_error_per_thread PASS"
        "DEBUG: second_thread_block=7FFE1000"
        "CHECK: thread_second PASS"
        "CHECK: thread_second_kernel_stack PASS"
        "CHECK: thread_second_block PASS"
        "CHECK: thread_second_stack PASS"
        "CHECK: thread_second_tib PASS"
        "CHECK: thread_destroyed PASS"
        "CHECK: thread_second_destroyed PASS"
        "CHECK: space_destroyed PASS"
        "TEST_RESULT: PASS"
    REJECT
        "PANIC:"
        "CPU_EXCEPTION:")

# The DOS and 16-bit Windows files the foreign-executable tests run
# (ADR-269): a .COM, an MZ program, an MZ stub before an LE header, an NE
# program, an NE library and a text file named as a .COM, all my own bytes.
set(FOREVER95_FOREIGN_DIR "${CMAKE_BINARY_DIR}/foreign")
set(FOREVER95_FOREIGN_NAMES HELLO.COM HELLO.EXE LE.EXE HELLO16.EXE NEDLL.DLL TEXT.COM)
set(foreign_outputs "")
foreach(name IN LISTS FOREVER95_FOREIGN_NAMES)
    list(APPEND foreign_outputs "${FOREVER95_FOREIGN_DIR}/${name}")
endforeach()
add_custom_command(
    OUTPUT ${foreign_outputs}
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tools/make_foreign_files.py"
            "${FOREVER95_FOREIGN_DIR}"
    DEPENDS "${CMAKE_SOURCE_DIR}/tools/make_foreign_files.py"
    COMMENT "Writing the foreign-executable test files"
    VERBATIM)
add_custom_target(foreign_files ALL DEPENDS ${foreign_outputs})

# Each of them read back by a reader of its own, and written the same again.
add_test(NAME tools.foreign_files
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_foreign_files.py"
            "${CMAKE_SOURCE_DIR}/tools" "${FOREVER95_FOREIGN_DIR}")
set_tests_properties(tools.foreign_files PROPERTIES
    LABELS "host"
    PASS_REGULAR_EXPRESSION "foreign_files: PASS")

# The DOS programs M0 runs (ADR-273), assembled from their sources by the
# kernel's own assembler and cut to their bytes, in every tree.
set(FOREVER95_DOS_DIR "${CMAKE_BINARY_DIR}/dos")
set(dos_outputs "")
foreach(program HELLO.COM HELLO.EXE VECTORS.COM FAULT.COM SPIN.EXE FILES.COM DIRS.COM NOOUT.COM
        EX80.COM EXFF.COM)
    string(TOLOWER "${program}" stem)
    string(REPLACE "." "_" stem "${stem}")
    add_custom_command(
        OUTPUT "${FOREVER95_DOS_DIR}/${program}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${FOREVER95_DOS_DIR}"
        COMMAND "${CMAKE_ASM_COMPILER}" -c "${CMAKE_CURRENT_SOURCE_DIR}/dos/${stem}.S"
                -o "${FOREVER95_DOS_DIR}/${stem}.o"
        COMMAND "${CMAKE_OBJCOPY}" -O binary -j .text "${FOREVER95_DOS_DIR}/${stem}.o"
                "${FOREVER95_DOS_DIR}/${program}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/dos/${stem}.S"
        COMMENT "Assembling ${program}"
        VERBATIM)
    list(APPEND dos_outputs "${FOREVER95_DOS_DIR}/${program}")
endforeach()
add_custom_target(dos_programs ALL DEPENDS ${dos_outputs})

# The DOS test programs, built from their sources by the Open Watcom that
# builds the 16-bit Windows ones, over the kit in dos/kit; tools.dos_fixtures,
# beside tools.ne_fixtures at the end, checks them.
if(FOREVER95_CAN_BUILD_NE_FIXTURES)
    forever95_build_dos_fixture(NAME D1HELO SOURCES d1helo.c OUT_VARIABLE dos_d1helo_program)
    forever95_build_dos_fixture(NAME D1MEM SOURCES d1mem.c OUT_VARIABLE dos_d1mem_program)
    forever95_build_dos_fixture(NAME D1ENV SOURCES d1env.c OUT_VARIABLE dos_d1env_program)
    forever95_build_dos_fixture(NAME D1ENTC COM SOURCES d1entc.c OUT_VARIABLE dos_d1entc_program)
    forever95_build_dos_fixture(NAME D1BIOS SOURCES d1bios.c OUT_VARIABLE dos_d1bios_program)
    forever95_build_dos_fixture(NAME D1TMR SOURCES d1tmr.c OUT_VARIABLE dos_d1tmr_program)
    forever95_build_dos_fixture(NAME D1VID SOURCES d1vid.c OUT_VARIABLE dos_d1vid_program)
    forever95_build_dos_fixture(NAME D1SCR SOURCES d1scr.c OUT_VARIABLE dos_d1scr_program)
endif()

# The 16-bit Windows test programs (ADR-274), built from their sources by Open
# Watcom with the kit in w16/kit; tools.ne_fixtures, at the end, checks them.
if(FOREVER95_CAN_BUILD_NE_FIXTURES)
    forever95_build_ne_fixture(NAME W16PRINT SOURCES print.c OUT_VARIABLE w16_print_program)
    forever95_build_ne_fixture(NAME W16HELLO SOURCES hello.c OUT_VARIABLE w16_hello_program)
    forever95_build_ne_fixture(
        NAME W16DEMO SOURCES demo.c demohand.c demo.rc demo.icon OUT_VARIABLE w16_demo_program)
endif()

add_test(NAME tools.dos_hello
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_dos_programs.py"
            "${FOREVER95_DOS_DIR}")
set_tests_properties(tools.dos_hello PROPERTIES
    LABELS "host"
    PASS_REGULAR_EXPRESSION "dos_programs: PASS")

# The same files on a C: of their own, in C:\FOREIGN.
set(foreign_manifest "dir FOREIGN\n")
foreach(name IN LISTS FOREVER95_FOREIGN_NAMES)
    string(APPEND foreign_manifest "file FOREIGN\\${name} ${FOREVER95_FOREIGN_DIR}/${name}\n")
endforeach()
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/disks/foreign.txt" CONTENT "${foreign_manifest}"
    @ONLY)
forever95_build_disk(
    NAME foreign
    MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/disks/foreign.txt"
    FILES ${foreign_outputs}
    OUT_VARIABLE FOREVER95_DISK_FOREIGN)

# The PE suites need a real Windows executable, which needs a clang that can
# target windows-gnu and a linker with the i386pe emulation. Where those are
# missing the kernel and every boot suite still build and run.
if(FOREVER95_CAN_BUILD_PE_FIXTURES)
    forever95_build_pe_fixture(
        NAME app
        SOURCE app.c
        DEF kernel32.def
        PROFILE mapping
        EXIT_CODE 42
        OUTPUT "FOREVER95-DATA-MARKER"
        OUT_VARIABLE FOREVER95_APP_FIXTURE)

    forever95_add_qemu_test(
        NAME pe.parse
        APP "${FOREVER95_APP_FIXTURE}"
        LABELS "pe"
        EXPECT
            "TEST_BEGIN: pe.parse"
            "PE: machine=i386"
            "PE: format=PE32"
            "PE: subsystem=CUI"
            "CHECK: pe_headers PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # One malformed image per rejection the parser is required to make, each
    # differing from the accepted fixture in exactly one field.
    # Separated by | rather than ; because a list of lists flattens.
    set(pe_parse_defects
        "bad_mz|bad-mz|BAD_MZ"
        "truncated_lfanew|truncated-lfanew|TRUNCATED"
        "bad_signature|bad-signature|BAD_PE_SIGNATURE"
        "wrong_machine|wrong-machine|WRONG_MACHINE"
        "pe32plus|pe32plus|NOT_PE32"
        "truncated_optional|truncated-optional|TRUNCATED"
        "many_sections|many-sections|TOO_MANY_SECTIONS")

    foreach(entry IN LISTS pe_parse_defects)
        string(REPLACE "|" ";" fields "${entry}")
        list(GET fields 0 defect_name)
        list(GET fields 1 defect_id)
        list(GET fields 2 defect_error)

        forever95_add_pe_defect("${defect_name}" "${defect_id}" defect_file)

        forever95_add_qemu_test(
            NAME pe.parse_${defect_name}
            SUITE pe.parse
            APP "${defect_file}"
            LABELS "pe;negative"
            EXPECT_FAILURE
            EXPECT
                "PE_ERROR: ${defect_error}"
                "CHECK: pe_headers FAIL"
            REJECT
                "TEST_RESULT: PASS")
    endforeach()

    # Mapping the image the parser accepted, and the clipped-raw variant whose
    # .data raw size overruns into the next section's bytes. Both must map to
    # exactly the same result.
    forever95_add_pe_defect("clipped_raw" "clipped-raw" clipped_raw_fixture)

    forever95_add_qemu_test(
        NAME pe.map
        APP "${FOREVER95_APP_FIXTURE}"
        LABELS "pe"
        EXPECT
            "TEST_BEGIN: pe.map"
            "CHECK: image_mapped PASS"
            "CHECK: section_text PASS"
            "CHECK: section_data PASS"
            "CHECK: bss_zero PASS"
            "CHECK: raw_clipped PASS"
            "CHECK: entrypoint_in_image PASS"
            "CHECK: image_protection PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_add_qemu_test(
        NAME pe.map_clipped_raw
        SUITE pe.map
        APP "${clipped_raw_fixture}"
        LABELS "pe"
        EXPECT
            "CHECK: section_data PASS"
            "CHECK: raw_clipped PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # M18. The DLL at the end of the chain, which is also a DLL where the program
    # belongs: the loader has to tell the two kinds apart (ADR-043).
    # Linked a megabyte apart, so both load where they asked to be and D13RELO
    # is left to cover the DLL that has to move.
    forever95_build_pe_library(
        NAME LIBB.DLL
        SOURCE lib_b.c
        EXPORTS lib_b.def
        DEF kernel32_libb.def
        IMAGE_BASE 0x10100000
        OUT_VARIABLE FOREVER95_LIBB_FIXTURE)

    forever95_build_pe_library(
        NAME LIBA.DLL
        SOURCE lib_a.c
        EXPORTS lib_a.def
        LIBRARIES lib_b_liba.def
        OUT_VARIABLE FOREVER95_LIBA_FIXTURE)

    # TG9's acceptance for boot objects: the same objects loaded, freed and
    # loaded again, with nothing left behind and nothing changed (ADR-048).
    forever95_add_qemu_test(
        NAME boot.object_reuse
        ALSO_CPU 486
        APP "${FOREVER95_APP_FIXTURE}"
        LIBRARIES "${FOREVER95_LIBA_FIXTURE}" "${FOREVER95_LIBB_FIXTURE}"
        LABELS "boot;dll"
        EXPECT
            "TEST_BEGIN: boot.object_reuse"
            "CHECK: dll_same_base PASS"
            "CHECK: dll_dependency_reloaded PASS"
            "CHECK: dll_cycle_returns_memory PASS"
            "CHECK: exe_reloaded PASS"
            "CHECK: boot_objects_intact PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_build_pe_fixture(
        NAME app_dll
        SOURCE app_dll.c
        DEF kernel32_dll.def
        LIBRARIES lib_a.def lib_b.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_DLL_FIXTURE)

    forever95_add_qemu_test(
        NAME pe.dll_imports
        APP "${FOREVER95_APP_DLL_FIXTURE}"
        LIBRARIES "${FOREVER95_LIBA_FIXTURE}" "${FOREVER95_LIBB_FIXTURE}"
        LABELS "pe;dll"
        EXPECT
            "CHECK: dll_loaded PASS"
            "CHECK: dll_dependency_loaded PASS"
            "CHECK: dll_preferred_base PASS"
            "CHECK: dll_imports_resolved PASS"
            "CHECK: dll_image_registered PASS"
            "CHECK: kernel_stack_restored PASS"
            "CHECK: dll_call PASS"
            "CHECK: dll_ordinal PASS"
            "CHECK: dll_data PASS"
            "CHECK: dll_shared_data PASS"
            "CHECK: dll_dependency PASS"
            "CHECK: stack_balance PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # Refused before entry, each naming the DLL it is about. LIBB is imported
    # both by the program and by LIBA, so the name has to be the innermost
    # failure's whichever import reaches it first.
    forever95_add_qemu_test(
        NAME pe.dll_missing
        SUITE pe.dll_imports
        APP "${FOREVER95_APP_DLL_FIXTURE}"
        LIBRARIES "${FOREVER95_LIBA_FIXTURE}"
        LABELS "pe;dll;negative"
        EXPECT_FAILURE
        EXPECT
            "PE_ERROR: DLL_NOT_FOUND LIBB.DLL"
            "CHECK: dll_loaded FAIL"
        REJECT
            "APP: entered"
            "TEST_RESULT: PASS")

    set(pe_library_defects
        "dll_symbol_missing|export-renamed|UNKNOWN_IMPORT LIBB.DLL!LibBTwice"
        "dll_bad_export|export-names-overflow|BAD_EXPORT_DIRECTORY LIBB.DLL"
        "dll_forwarded|export-forwarded|EXPORT_FORWARDED LIBB.DLL!LibBTwice"
        "dll_not_dll|dll-flag-clear|NOT_DLL LIBB.DLL")

    foreach(entry IN LISTS pe_library_defects)
        string(REPLACE "|" ";" fields "${entry}")
        list(GET fields 0 defect_name)
        list(GET fields 1 defect_id)
        list(GET fields 2 defect_error)

        forever95_add_library_defect("${defect_name}" "${defect_id}"
            "${FOREVER95_LIBB_FIXTURE}" defect_file)

        forever95_add_qemu_test(
            NAME pe.${defect_name}
            SUITE pe.dll_imports
            APP "${FOREVER95_APP_DLL_FIXTURE}"
            LIBRARIES "${FOREVER95_LIBA_FIXTURE}" "${defect_file}"
            LABELS "pe;dll;negative"
            EXPECT_FAILURE
            EXPECT
                "PE_ERROR: ${defect_error}"
                "CHECK: dll_loaded FAIL"
            REJECT
                "APP: entered"
                "TEST_RESULT: PASS")
    endforeach()

    # M18 DllMain. LIBC imports LIBD, so LIBD attaches first and detaches last.
    forever95_build_pe_library(
        NAME LIBD.DLL
        SOURCE lib_d.c
        EXPORTS lib_d.def
        DEF kernel32_attach_dll.def
        ENTRY _DllMain@12
        IMAGE_BASE 0x10100000
        OUT_VARIABLE FOREVER95_LIBD_FIXTURE)

    forever95_build_pe_library(
        NAME LIBC.DLL
        SOURCE lib_c.c
        EXPORTS lib_c.def
        DEF kernel32_attach_dll.def
        LIBRARIES lib_d_libc.def
        ENTRY _DllMain@12
        OUT_VARIABLE FOREVER95_LIBC_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_attach
        SOURCE app_attach.c
        DEF kernel32_attach.def
        LIBRARIES lib_c.def lib_d_app.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_ATTACH_FIXTURE)

    # The detaches finish the line the program started, in reverse attach order
    # and each told the process is ending.
    forever95_add_qemu_test(
        NAME pe.dll_attach
        APP "${FOREVER95_APP_ATTACH_FIXTURE}"
        LIBRARIES "${FOREVER95_LIBC_FIXTURE}" "${FOREVER95_LIBD_FIXTURE}"
        LABELS "pe;dll"
        EXPECT
            "CHECK: kernel_stack_restored PASS"
            "CHECK: attach_once PASS"
            "CHECK: attach_order PASS"
            "CHECK: attach_reserved PASS"
            "CHECK: attach_instance PASS"
            "CHECK: stack_balance PASS"
            "APP_STDOUT: DETACH=CD"
            "CHECK: dll_detached PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "APP: fault"
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_build_pe_library(
        NAME LIBF.DLL
        SOURCE lib_f.c
        EXPORTS lib_f.def
        ENTRY _DllMain@12
        OUT_VARIABLE FOREVER95_LIBF_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_refused
        SOURCE app_refused.c
        DEF kernel32_attach.def
        LIBRARIES lib_f.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_REFUSED_FIXTURE)

    forever95_add_qemu_test(
        NAME pe.dll_init_failed
        SUITE pe.dll_attach
        APP "${FOREVER95_APP_REFUSED_FIXTURE}"
        LIBRARIES "${FOREVER95_LIBF_FIXTURE}"
        LABELS "pe;dll;negative"
        EXPECT_FAILURE
        EXPECT
            "APP: entered"
            "APP: fault DllMain LIBF.DLL"
        REJECT
            "APP_STDOUT:"
            "APP_EXIT:"
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_build_pe_fixture(
        NAME app_modules
        SOURCE app_modules.c
        DEF kernel32_modules.def
        LIBRARIES lib_a_modules.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_MODULES_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.modules
        APP "${FOREVER95_APP_MODULES_FIXTURE}"
        LIBRARIES "${FOREVER95_LIBA_FIXTURE}" "${FOREVER95_LIBB_FIXTURE}"
        LABELS "win32;dll"
        EXPECT
            "CHECK: kernel_stack_restored PASS"
            "CHECK: gmh_null PASS"
            "CHECK: gmh_program PASS"
            "CHECK: gmh_name PASS"
            "CHECK: gmh_no_extension PASS"
            "CHECK: gmh_case PASS"
            "CHECK: gmh_dependency PASS"
            "CHECK: gmh_missing PASS"
            "CHECK: gpa_ordinal PASS"
            "CHECK: gpa_missing PASS"
            "CHECK: gpa_bad_handle PASS"
            "CHECK: gpa_kernel32 PASS"
            "CHECK: filename_dll PASS"
            "CHECK: modules_last_error PASS"
            "CHECK: stack_balance PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "APP: fault"
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_build_pe_fixture(
        NAME app_loadlib
        SOURCE app_loadlib.c
        DEF kernel32_loadlib.def
        LIBRARIES lib_b_loadlib.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_LOADLIB_FIXTURE)

    # LoadLibraryExA: LIBC.DLL loaded as data, its import LIBD.DLL left alone.
    forever95_build_pe_fixture(
        NAME app_load_data
        SOURCE app_load_data.c
        DEF kernel32_load_data.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_LOAD_DATA_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.load_library_ex
        APP "${FOREVER95_APP_LOAD_DATA_FIXTURE}"
        LIBRARIES "${FOREVER95_LIBC_FIXTURE}" "${FOREVER95_LIBD_FIXTURE}"
        LABELS "win32;dll"
        EXPECT
            "CHECK: load_data_odd PASS"
            "CHECK: load_data_freed PASS"
            "CHECK: load_data_plain PASS"
            "CHECK: load_data_file_handle PASS"
            "CHECK: thread_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:")

    # A library file that is not a PE image at all, which LoadLibraryA has to
    # refuse as a bad format rather than as missing.
    set(FOREVER95_TEXT_LIBRARY "${CMAKE_BINARY_DIR}/tests/modules/text/TEXT.DLL")
    file(WRITE "${FOREVER95_TEXT_LIBRARY}" "Not a DLL, only named like one.\n")

    forever95_add_qemu_test(
        NAME k32.loadlibrary
        APP "${FOREVER95_APP_LOADLIB_FIXTURE}"
        LIBRARIES "${FOREVER95_LIBB_FIXTURE}" "${FOREVER95_LIBC_FIXTURE}"
                  "${FOREVER95_LIBD_FIXTURE}" "${FOREVER95_LIBF_FIXTURE}"
                  "${FOREVER95_TEXT_LIBRARY}"
        LABELS "win32;dll"
        EXPECT
            "CHECK: kernel_stack_restored PASS"
            "CHECK: load_null PASS"
            "CHECK: load_missing PASS"
            "CHECK: load_not_dll PASS"
            "CHECK: load_init_failed PASS"
            "CHECK: load_attach PASS"
            "CHECK: load_twice_same PASS"
            "CHECK: free_keeps_loaded PASS"
            "CHECK: free_unloads PASS"
            "CHECK: reload_after_free PASS"
            "CHECK: load_static_same PASS"
            "CHECK: free_static_stays PASS"
            "CHECK: free_bad PASS"
            "CHECK: load_kernel32 PASS"
            "CHECK: stack_balance PASS"
            "APP_STDOUT: FREE=cd"
            "APP_STDOUT: AGAIN=cd"
            "CHECK: dll_unmapped PASS"
            "CHECK: memory_returned PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "APP: fault"
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_add_qemu_test(
        NAME pe.not_executable
        SUITE pe.parse
        APP "${FOREVER95_LIBB_FIXTURE}"
        LABELS "pe;dll;negative"
        EXPECT_FAILURE
        EXPECT
            "PE_ERROR: NOT_EXECUTABLE"
            "CHECK: pe_headers FAIL"
        REJECT
            "TEST_RESULT: PASS")

    forever95_build_pe_fixture(
        NAME app_exit
        SOURCE app_exit.c
        DEF kernel32_exit.def
        PROFILE minimal
        EXIT_CODE 42
        OUT_VARIABLE FOREVER95_APP_EXIT_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_return
        SOURCE app_return.c
        PROFILE minimal
        EXIT_CODE 0
        OUT_VARIABLE FOREVER95_APP_RETURN_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_write
        SOURCE app_write.c
        DEF kernel32_write.def
        PROFILE minimal
        EXIT_CODE 0
        OUTPUT "HELLO-WIN32"
        OUT_VARIABLE FOREVER95_APP_WRITE_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_read
        SOURCE app_read.c
        DEF kernel32_read.def
        PROFILE minimal
        EXIT_CODE 0
        OUT_VARIABLE FOREVER95_APP_READ_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_meta
        SOURCE app_meta.c
        DEF kernel32_meta.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_META_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_fault
        SOURCE app_fault.c
        DEF kernel32_fault.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_FAULT_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_syscall
        SOURCE app_syscall.c
        DEF kernel32_syscall.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_SYSCALL_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_syscall_bad_id
        SOURCE app_syscall_bad.c
        DEF kernel32_exit.def
        PROFILE minimal
        DEFINES BAD_SYSCALL_ID=0x0FFF
        OUT_VARIABLE FOREVER95_APP_SYSCALL_BAD_ID_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_syscall_bad_namespace
        SOURCE app_syscall_bad.c
        DEF kernel32_exit.def
        PROFILE minimal
        DEFINES BAD_SYSCALL_ID=0x6000
        OUT_VARIABLE FOREVER95_APP_SYSCALL_BAD_NAMESPACE_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_syscall_retired_namespace
        SOURCE app_syscall_bad.c
        DEF kernel32_exit.def
        PROFILE minimal
        DEFINES BAD_SYSCALL_ID=0x4003
        OUT_VARIABLE FOREVER95_APP_SYSCALL_RETIRED_NAMESPACE_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_syscall_component_call
        SOURCE app_syscall_bad.c
        DEF kernel32_exit.def
        PROFILE minimal
        DEFINES BAD_SYSCALL_ID=0xE000
        OUT_VARIABLE FOREVER95_APP_SYSCALL_COMPONENT_CALL_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_syscall_stray_return
        SOURCE app_syscall_bad.c
        DEF kernel32_exit.def
        PROFILE minimal
        DEFINES BAD_SYSCALL_ID=0xF001
        OUT_VARIABLE FOREVER95_APP_SYSCALL_STRAY_RETURN_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_fault_kernel
        SOURCE app_fault_kernel.c
        DEF kernel32_fault.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_FAULT_KERNEL_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_nls
        SOURCE app_nls.c
        DEF kernel32_nls.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_NLS_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_handles
        SOURCE app_handles.c
        DEF kernel32_handles.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_HANDLES_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_wctomb
        SOURCE app_wctomb.c
        DEF kernel32_wctomb.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_WCTMB_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_mem
        SOURCE app_mem.c
        DEF kernel32_mem.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_MEM_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_vprotect
        SOURCE app_vprotect.c
        DEF kernel32_vprotect.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_VPROTECT_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_noaccess
        SOURCE app_noaccess.c
        DEF kernel32_noaccess.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_NOACCESS_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_sysinfo
        SOURCE app_sysinfo.c
        DEF kernel32_sysinfo.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_SYSINFO_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_seh
        SOURCE app_seh.c
        DEF kernel32_seh.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_SEH_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_seh_dispatch
        SOURCE app_seh_dispatch.c
        DEF kernel32_seh_dispatch.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_SEH_DISPATCH_FIXTURE)

    set(seh_frame_cases static order offset)
    foreach(frames_case IN LISTS seh_frame_cases)
        list(FIND seh_frame_cases ${frames_case} frames_index)
        math(EXPR frames_number "${frames_index} + 1")
        forever95_build_pe_fixture(
            NAME app_seh_frame_${frames_case}
            SOURCE app_seh_frames.c
            DEF kernel32_seh_frames.def
            PROFILE minimal
            DEFINES FRAMES_CASE=${frames_number}
            OUT_VARIABLE FOREVER95_APP_SEH_FRAME_${frames_case}_FIXTURE)
    endforeach()

    forever95_build_pe_library(
        NAME RAISEDLL.DLL
        SOURCE lib_raise.c
        EXPORTS lib_raise.def
        DEF kernel32_raise_dll.def
        ENTRY _DllMain@12
        OUT_VARIABLE FOREVER95_RAISEDLL_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_callback_unwind
        SOURCE app_callback_unwind.c
        DEF kernel32_callback_unwind.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_CALLBACK_UNWIND_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_debugbreak_seh
        SOURCE app_debugbreak_seh.c
        DEF kernel32_debugbreak_seh.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_DEBUGBREAK_SEH_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_fault_seh
        SOURCE app_fault_seh.c
        DEF kernel32_fault_seh.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_FAULT_SEH_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_seh_top
        SOURCE app_seh_top.c
        DEF kernel32_seh_top.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_SEH_TOP_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_seh_continue
        SOURCE app_seh_continue.c
        DEF kernel32_seh_continue.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_SEH_CONTINUE_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_seh_continue_cs
        SOURCE app_seh_continue.c
        DEF kernel32_seh_continue.def
        PROFILE minimal
        DEFINES CONTINUE_KERNEL_CS=1
        OUT_VARIABLE FOREVER95_APP_SEH_CONTINUE_CS_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_seh_unhandled
        SOURCE app_seh_unhandled.c
        DEF kernel32_seh_unhandled.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_SEH_UNHANDLED_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_seh_unwind
        SOURCE app_seh_unwind.c
        DEF kernel32_seh_unwind.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_SEH_UNWIND_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_winspool
        SOURCE app_winspool.c
        DEF kernel32_winspool.def
        LIBRARIES winspool_winspool.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_WINSPOOL_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_winspool_stubs
        SOURCE app_winspool_stubs.c
        DEF kernel32_winspool_stubs.def
        LIBRARIES winspool_winspool_stubs.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_WINSPOOL_STUBS_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_dll_stub
        SOURCE app_dll_stub.c
        DEF kernel32_dll_stub.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_DLL_STUB_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_seh_filter
        SOURCE app_seh_filter.c
        DEF kernel32_seh_filter.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_SEH_FILTER_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_hist
        SOURCE app_hist.c
        DEF kernel32_historical.def
        PROFILE minimal
        EXIT_CODE 0
        OUT_VARIABLE FOREVER95_APP_HIST_FIXTURE)

    # Linked for 1 MiB, which is where the kernel is, so it collides with its
    # preferred base on every boot and can only run if it is moved.
    forever95_build_pe_fixture(
        NAME app_reloc
        SOURCE app_reloc.c
        DEF kernel32_reloc.def
        PROFILE minimal
        IMAGE_BASE 0x100000
        RELOCATABLE
        OUTPUT "RELOCATED"
        OUT_VARIABLE FOREVER95_APP_RELOC_FIXTURE)

    # Each is the relocatable program with one thing wrong, and each has to be
    # refused before a byte of it runs. The first two are sound tables the
    # image is not allowed to use.
    set(pe_reloc_defects
        "reloc_stripped|reloc-stripped|PREFERRED_BASE_UNAVAILABLE"
        "reloc_no_directory|reloc-no-directory|PREFERRED_BASE_UNAVAILABLE"
        "reloc_bad_type|reloc-bad-type|UNSUPPORTED_RELOC_TYPE"
        "reloc_block_empty|reloc-block-empty|BAD_RELOC_BLOCK"
        "reloc_block_overrun|reloc-block-overrun|BAD_RELOC_BLOCK"
        "reloc_target_outside|reloc-target-outside|RELOC_OUTSIDE_IMAGE")

    foreach(entry IN LISTS pe_reloc_defects)
        string(REPLACE "|" ";" fields "${entry}")
        list(GET fields 0 defect_name)
        list(GET fields 1 defect_id)

        list(GET fields 2 defect_error)

        forever95_add_pe_defect("${defect_name}" "${defect_id}" defect_file
            "${FOREVER95_APP_RELOC_FIXTURE}")

        forever95_add_qemu_test(
            NAME pe.${defect_name}
            SUITE pe.reloc
            APP "${defect_file}"
            LABELS "pe;negative"
            EXPECT_FAILURE
            EXPECT
                "PE_ERROR: ${defect_error}"
                "CHECK: image_mapped FAIL"
            REJECT
                "TEST_RESULT: PASS"
                "APP: entered")
    endforeach()

    # M17: the program is linked for where the kernel is, so the loader has to
    # move it. The suite checks the image against the file before the program
    # runs, and the program then checks itself from the inside.
    forever95_add_qemu_test(
        NAME pe.reloc
        APP "${FOREVER95_APP_RELOC_FIXTURE}"
        LABELS "pe"
        EXPECT
            "TEST_BEGIN: pe.reloc"
            "CHECK: image_mapped PASS"
            "DEBUG: pe_preferred_base=00100000"
            "CHECK: image_relocated PASS"
            "CHECK: reloc_applied PASS"
            "CHECK: reloc_only_sites PASS"
            "CHECK: header_preserved PASS"
            "CHECK: entrypoint_in_image PASS"
            "APP: entered"
            "APP_STDOUT: RELOCATED${FOREVER95_CR}"
            "CHECK: kernel_stack_restored PASS"
            "CHECK: reloc_code PASS"
            "CHECK: reloc_data PASS"
            "CHECK: reloc_image_base PASS"
            "CHECK: reloc_header PASS"
            "CHECK: reloc_module_handle PASS"
            "CHECK: stack_balance PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # Imports one name that never has a body and cannot terminate itself, so
    # the trap is the only way this program can ever stop.
    forever95_build_pe_fixture(
        NAME app_unimpl
        SOURCE app_unimpl.c
        DEF kernel32_unimpl.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_UNIMPL_FIXTURE)

    forever95_add_qemu_test(
        NAME pe.imports
        APP "${FOREVER95_APP_FIXTURE}"
        LABELS "pe"
        EXPECT
            "TEST_BEGIN: pe.imports"
            "IMPORT: KERNEL32.DLL!ExitProcess"
            "CHECK: import_resolved PASS"
            "CHECK: import_count PASS"
            "CHECK: iat_patched PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # One malformed image per rejection the import walk is required to make.
    set(pe_import_defects
        "unknown_dll|unknown-dll|DLL_NOT_FOUND MISSING.DLL"
        "unknown_symbol|unknown-symbol|UNKNOWN_IMPORT KERNEL32.DLL!MissingName"
        "ordinal_import|ordinal-import|UNKNOWN_IMPORT KERNEL32.DLL!#1"
        "ordinal_import_advapi32|ordinal-import-advapi32|UNKNOWN_IMPORT ADVAPI32.DLL!#1"
        "bad_import_rva|bad-import-rva|BAD_RVA"
        "unterminated_dll_name|unterminated-dll-name|UNTERMINATED_DLL_NAME"
        "unterminated_import_name|unterminated-import-name|UNTERMINATED_IMPORT_NAME"
        "tls_directory|tls-directory|TLS_UNSUPPORTED")

    foreach(entry IN LISTS pe_import_defects)
        string(REPLACE "|" ";" fields "${entry}")
        list(GET fields 0 defect_name)
        list(GET fields 1 defect_id)
        list(GET fields 2 defect_error)

        forever95_add_pe_defect("${defect_name}" "${defect_id}" defect_file)

        forever95_add_qemu_test(
            NAME pe.imports_${defect_name}
            SUITE pe.imports
            APP "${defect_file}"
            LABELS "pe;negative"
            EXPECT_FAILURE
            EXPECT
                "PE_ERROR: ${defect_error}"
                "CHECK: import_resolved FAIL"
            REJECT
                "TEST_RESULT: PASS"
                "IMPORT: KERNEL32.DLL!ExitProcess")
    endforeach()

    # M7: the whole chain end to end -- mapped, IAT patched, entered through the
    # stdcall boundary, terminated. The exit code is asserted by the harness
    # rather than by the kernel, so the two fixtures can share one suite.
    forever95_add_qemu_test(
        NAME k32.exitprocess
        APP "${FOREVER95_APP_EXIT_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.exitprocess"
            "APP: entered"
            "APP_EXIT: 42"
            "CHECK: kernel_stack_restored PASS"
            "CHECK: exit_code PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # An entry point that returns instead of exiting is an ExitProcess(0).
    forever95_add_qemu_test(
        NAME k32.exitprocess_return
        SUITE k32.exitprocess
        APP "${FOREVER95_APP_RETURN_FIXTURE}"
        LABELS "win32"
        EXPECT
            "APP: entered"
            "APP_EXIT: 0"
            "CHECK: exit_code PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # The fixture whose imports resolve but whose first call has no body. This
    # is what proves the registered names are more than a loader formality. It
    # names QT_Thunk because that one never acquires a body (there is no 16-bit
    # code to call, ADR-165): a name that did would leave the test passing on
    # the strength of a program that simply ran.
    forever95_add_qemu_test(
        NAME k32.unimplemented
        SUITE k32.exitprocess
        APP "${FOREVER95_APP_UNIMPL_FIXTURE}"
        LABELS "win32;negative"
        EXPECT_FAILURE
        EXPECT
            "APP: entered"
            "K32_UNIMPLEMENTED: QT_Thunk"
            "CHECK: kernel_stack_restored PASS"
            "CHECK: exit_code FAIL"
        REJECT
            "TEST_RESULT: PASS"
            "APP_EXIT:")

    # M8: the program produces its output through Win32. The line is written in
    # two calls and the tail in a third, so the log proves that a line is framed
    # once however many calls built it, and that a line the program never
    # finished still reaches the log.
    #
    # Rejecting a marker followed by nothing but the CR is what distinguishes
    # framing per line from framing per call: the per-call device emits exactly
    # that when the second write arrives.
    forever95_add_qemu_test(
        NAME k32.writefile
        APP "${FOREVER95_APP_WRITE_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.writefile"
            "CHECK: stdout_handle PASS"
            "CHECK: stdout_type_char PASS"
            "CHECK: stdhandle_bad_selector PASS"
            "CHECK: filetype_bad_handle PASS"
            "CHECK: write_overlapped_rejected PASS"
            "CHECK: write_null_written PASS"
            "CHECK: write_null_buffer PASS"
            "CHECK: write_bad_buffer PASS"
            "CHECK: write_count_not_writable PASS"
            "CHECK: write_bad_handle PASS"
            "CHECK: write_stdin_denied PASS"
            "CHECK: write_zero_bytes PASS"
            "CHECK: write_keeps_last_error PASS"
            "APP: entered"
            "APP_STDOUT: HELLO-WIN32${FOREVER95_CR}"
            "APP_STDOUT: TAIL-NO-NEWLINE"
            "APP_EXIT: 0"
            "CHECK: kernel_stack_restored PASS"
            "CHECK: app_write_result PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP_STDOUT: ${FOREVER95_CR}"
            "APP_STDOUT: MUST-NOT-APPEAR"
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # M16: the program copies standard input to standard output two bytes at a
    # time. The line is asserted with the newline the device adds when it
    # flushes an unfinished line at exit, which pins it to exactly "abc": a
    # marker without it would also match a line that went on to say more.
    set(k32_readfile_error_checks
        "CHECK: read_overlapped_rejected PASS"
        "CHECK: read_null_count PASS"
        "CHECK: read_null_buffer PASS"
        "CHECK: read_readonly_buffer PASS"
        "CHECK: read_bad_handle PASS"
        "CHECK: read_stdout_denied PASS"
        "CHECK: read_zero_bytes PASS")
    set(k32_readfile_after_checks
        "APP_EXIT: 0"
        "CHECK: kernel_stack_restored PASS"
        "CHECK: app_read_result PASS"
        "CHECK: read_end_of_input PASS"
        "CHECK: read_keeps_last_error PASS"
        "TEST_RESULT: PASS")
    set(k32_readfile_rejects
        "APP_STDOUT: MUST-NOT-APPEAR"
        "PE_ERROR:"
        "K32_UNIMPLEMENTED:"
        "PANIC:"
        "CPU_EXCEPTION:")

    forever95_add_qemu_test(
        NAME k32.readfile
        APP "${FOREVER95_APP_READ_FIXTURE}"
        INPUT "${FOREVER95_INPUT_ECHO}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.readfile"
            ${k32_readfile_error_checks}
            "APP: entered"
            "APP_STDOUT: abc${FOREVER95_LF}"
            ${k32_readfile_after_checks}
        REJECT
            ${k32_readfile_rejects})

    # Without an input module stdin has already ended, so the same program
    # echoes nothing and still exits zero.
    forever95_add_qemu_test(
        NAME k32.readfile_empty
        SUITE k32.readfile
        APP "${FOREVER95_APP_READ_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.readfile"
            ${k32_readfile_error_checks}
            "APP: entered"
            ${k32_readfile_after_checks}
        REJECT
            "APP_STDOUT:"
            ${k32_readfile_rejects})

    # M9: the program calls every metadata entry point, validates each answer
    # against the contract's own literals, and reports what it found as the
    # status it exits with. The CHECK lines below are that report decoded; the
    # APP_STDOUT lines are the values themselves, asserted independently.
    forever95_add_qemu_test(
        NAME k32.metadata
        APP "${FOREVER95_APP_META_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.metadata"
            "APP: entered"
            "APP_STDOUT: ENV=PATH=C:${FOREVER95_BACKSLASH}"
            "APP_STDOUT: ENV=TEMP=C:${FOREVER95_BACKSLASH}WINDOWS${FOREVER95_BACKSLASH}TEMP"
            "APP_STDOUT: ENV=COMSPEC=C:${FOREVER95_BACKSLASH}WINDOWS${FOREVER95_BACKSLASH}COMMAND.COM"
            "APP_STDOUT: CMDLINE=C:${FOREVER95_BACKSLASH}APP.EXE"
            "APP_STDOUT: MODULE=C:${FOREVER95_BACKSLASH}APP.EXE"
            "APP_STDOUT: VERSION=C0000004"
            "CHECK: command_line PASS"
            "CHECK: module_name PASS"
            "CHECK: environment PASS"
            "CHECK: startup_info PASS"
            "CHECK: getversion PASS"
            "CHECK: last_error PASS"
            "CHECK: module_truncated PASS"
            "CHECK: module_invalid PASS"
            "CHECK: stack_balance PASS"
            "CHECK: kernel_stack_restored PASS"
            "CHECK: process_params_in_arena PASS"
            "CHECK: startup_block_read_only PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # A null startup information block is an application fault, and one the
    # hardware cannot report while paging is off. Terminating normally would
    # mean it had been accepted, so any APP_EXIT: at all fails this test.
    forever95_add_qemu_test(
        NAME k32.metadata_null_startupinfo
        SUITE k32.metadata
        APP "${FOREVER95_APP_FAULT_FIXTURE}"
        LABELS "win32;negative"
        EXPECT_FAILURE
        EXPECT
            "APP: entered"
            "APP: fault GetStartupInfoA"
            "CHECK: startup_info FAIL"
        REJECT
            "TEST_RESULT: PASS"
            "APP_EXIT:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # A block that is not null but lies in the kernel's image is the same
    # fault: the call cannot report failure, and the kernel must not write
    # there for the program (ADR-057).
    forever95_add_qemu_test(
        NAME k32.metadata_bad_startupinfo
        SUITE k32.metadata
        APP "${FOREVER95_APP_FAULT_KERNEL_FIXTURE}"
        LABELS "win32;negative"
        EXPECT_FAILURE
        EXPECT
            "APP: entered"
            "APP: fault GetStartupInfoA"
            "CHECK: startup_info FAIL"
        REJECT
            "TEST_RESULT: PASS"
            "APP_EXIT:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # M10: the code page profile, judged by the program and reported the same
    # way the metadata suite's is.
    forever95_add_qemu_test(
        NAME k32.nls
        APP "${FOREVER95_APP_NLS_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.nls"
            "APP: entered"
            "APP_STDOUT: ACP=1252"
            "APP_STDOUT: OEMCP=437"
            "APP_STDOUT: CPINFO-ACP=MAX=1 DEF=3F"
            "APP_STDOUT: CPINFO-OEM=MAX=1 DEF=3F"
            "CHECK: acp_1252 PASS"
            "CHECK: oemcp_437 PASS"
            "CHECK: cpinfo_acp PASS"
            "CHECK: cpinfo_oem PASS"
            "CHECK: cpinfo_normalized PASS"
            "CHECK: cpinfo_unsupported PASS"
            "CHECK: cpinfo_null PASS"
            "CHECK: nls_last_error PASS"
            "CHECK: stack_balance PASS"
            "CHECK: kernel_stack_restored PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # CloseHandle, SetStdHandle, FlushFileBuffers and SetFilePointer, which the
    # preserved printf program imports and never calls on a clean run. The
    # evidence lines are asserted besides the verdict: FLUSH=ABC only arrives
    # as one line if the flush in the middle of it emitted nothing, and
    # AFTER-CLOSE=OK only arrives intact if the write to the closed stderr put
    # nothing in front of it.
    forever95_add_qemu_test(
        NAME k32.handles
        APP "${FOREVER95_APP_HANDLES_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.handles"
            "APP: entered"
            "APP_STDOUT: FLUSH=ABC${FOREVER95_LF}"
            "APP_STDOUT: REDIRECT=OK${FOREVER95_LF}"
            "APP_STDOUT: AFTER-CLOSE=OK${FOREVER95_LF}"
            "CHECK: close_bad PASS"
            "CHECK: close_std_stale PASS"
            "CHECK: close_twice PASS"
            "CHECK: setstd_bad_selector PASS"
            "CHECK: setstd_redirect PASS"
            "CHECK: setstd_unvalidated PASS"
            "CHECK: flush_output PASS"
            "CHECK: flush_input_denied PASS"
            "CHECK: flush_bad PASS"
            "CHECK: seek_char_refused PASS"
            "CHECK: seek_bad PASS"
            "CHECK: handles_last_error PASS"
            "CHECK: stack_balance PASS"
            "CHECK: kernel_stack_restored PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP_STDOUT: FLUSH=AB${FOREVER95_LF}"
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # WideCharToMultiByte over both code pages. The bytes the program got back
    # are printed as well as judged: E-ACUTE-OEM=82 beside E-ACUTE-ANSI=E9 is
    # CP_OEMCP and CP_ACP resolving to different pages, which GetCPInfo alone
    # never could show.
    forever95_add_qemu_test(
        NAME k32.widechar
        APP "${FOREVER95_APP_WCTMB_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.widechar"
            "APP: entered"
            "APP_STDOUT: WCTMB=HELLO${FOREVER95_LF}"
            "APP_STDOUT: E-ACUTE-OEM=82${FOREVER95_LF}"
            "APP_STDOUT: E-ACUTE-ANSI=E9${FOREVER95_LF}"
            "CHECK: wctomb_ascii PASS"
            "CHECK: wctomb_size_query PASS"
            "CHECK: wctomb_terminator PASS"
            "CHECK: wctomb_insufficient PASS"
            "CHECK: wctomb_default_char PASS"
            "CHECK: wctomb_custom_default PASS"
            "CHECK: wctomb_cp1252 PASS"
            "CHECK: wctomb_cp437 PASS"
            "CHECK: wctomb_bad_codepage PASS"
            "CHECK: wctomb_bad_flags PASS"
            "CHECK: wctomb_accepted_flags PASS"
            "CHECK: wctomb_bad_buffers PASS"
            "CHECK: wctomb_last_error PASS"
            "CHECK: stack_balance PASS"
            "CHECK: mbtowc PASS"
            "CHECK: compare_string PASS"
            "CHECK: kernel_stack_restored PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # M13: the seventeen names the Visual C++ 2.0 runtime imports for an empty
    # main(), resolved before entry. The kernel holds the table to its own list;
    # each IMPORT line is also asserted here, from a third copy of the list, so
    # the log and the verdict have to agree. The program then runs without
    # calling any of them but ExitProcess -- RtlUnwind above all must resolve
    # and never be reached.
    forever95_add_qemu_test(
        NAME pe.historical_imports
        APP "${FOREVER95_APP_HIST_FIXTURE}"
        LABELS "pe"
        EXPECT
            "TEST_BEGIN: pe.historical_imports"
            "IMPORT: KERNEL32.DLL!GetCPInfo"
            "IMPORT: KERNEL32.DLL!GetCommandLineA"
            "IMPORT: KERNEL32.DLL!GetVersion"
            "IMPORT: KERNEL32.DLL!ExitProcess"
            "IMPORT: KERNEL32.DLL!RtlUnwind"
            "IMPORT: KERNEL32.DLL!UnhandledExceptionFilter"
            "IMPORT: KERNEL32.DLL!GetModuleFileNameA"
            "IMPORT: KERNEL32.DLL!GetACP"
            "IMPORT: KERNEL32.DLL!GetOEMCP"
            "IMPORT: KERNEL32.DLL!GetEnvironmentStrings"
            "IMPORT: KERNEL32.DLL!GetStdHandle"
            "IMPORT: KERNEL32.DLL!GetFileType"
            "IMPORT: KERNEL32.DLL!GetStartupInfoA"
            "IMPORT: KERNEL32.DLL!VirtualFree"
            "IMPORT: KERNEL32.DLL!VirtualAlloc"
            "IMPORT: KERNEL32.DLL!WriteFile"
            "IMPORT: KERNEL32.DLL!GetLastError"
            "CHECK: historical_import_set PASS"
            "APP: entered"
            "APP_EXIT: 0"
            "CHECK: exit_code PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # M11: the program works through its own memory and reports what it saw. The
    # printed values are asserted separately: the base's low bits, whether the
    # released reservation came back where it was, and what is left of the 0xA5
    # it was filled with before release. Addresses themselves are never asserted.
    forever95_add_qemu_test(
        NAME k32.virtualalloc
        ALSO_CPU 486
        APP "${FOREVER95_APP_MEM_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.virtualalloc"
            "APP: entered"
            "APP_STDOUT: ALIGN=00000000"
            "APP_STDOUT: REALLOC=00000000"
            "APP_STDOUT: RESIDUE=00000000"
            "CHECK: reserve PASS"
            "CHECK: commit PASS"
            "CHECK: zero_fill PASS"
            "CHECK: release PASS"
            "CHECK: realloc_after_release PASS"
            "CHECK: decommit PASS"
            "CHECK: recommit_keeps_data PASS"
            "CHECK: zero_size PASS"
            "CHECK: bad_protection PASS"
            "CHECK: release_nonzero_size PASS"
            "CHECK: release_not_base PASS"
            "CHECK: commit_incompatible PASS"
            "CHECK: out_of_memory PASS"
            "CHECK: stack_balance PASS"
            "CHECK: win32_mapped PASS"
            "CHECK: noaccess_reserve PASS"
            "CHECK: many_regions PASS"
            "CHECK: kernel_stack_restored PASS"
            "CHECK: image_registered PASS"
            "CHECK: process_space PASS"
            "CHECK: space_destroyed PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # TG11: VirtualProtect and VirtualQuery, judged by the program, and the page
    # tables of the three pages it leaves behind, judged by the kernel, since
    # only they show what is enforced while the program runs at ring 0
    # (ADR-055). The two values it prints are what VirtualQuery said about its
    # own headers and about a committed page with no access.
    forever95_add_qemu_test(
        NAME k32.vprotect
        APP "${FOREVER95_APP_VPROTECT_FIXTURE}"
        LABELS "win32;mm"
        EXPECT
            "TEST_BEGIN: k32.vprotect"
            "APP: entered"
            "APP_STDOUT: IMAGE_PROTECT=00000002"
            "APP_STDOUT: NOACCESS_STATE=00001000"
            "CHECK: protect_readonly PASS"
            "CHECK: protect_restore PASS"
            "CHECK: protect_noaccess_keeps PASS"
            "CHECK: protect_refusals PASS"
            "CHECK: query_committed PASS"
            "CHECK: query_split PASS"
            "CHECK: query_reserved PASS"
            "CHECK: query_free PASS"
            "CHECK: query_image PASS"
            "CHECK: query_noaccess PASS"
            "CHECK: query_refusals PASS"
            "CHECK: vprotect_last_error PASS"
            "CHECK: stack_balance PASS"
            "CHECK: readonly_pte PASS"
            "CHECK: noaccess_pte PASS"
            "CHECK: readwrite_pte PASS"
            "CHECK: process_space PASS"
            "CHECK: space_destroyed PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # TG11: GetSystemInfo, whose values are fixed and checked by the program,
    # and GlobalMemoryStatus, whose last reading the program leaves behind for
    # the kernel to hold to its own figures (ADR-055).
    forever95_add_qemu_test(
        NAME k32.sysinfo
        APP "${FOREVER95_APP_SYSINFO_FIXTURE}"
        LABELS "win32;mm"
        EXPECT
            "TEST_BEGIN: k32.sysinfo"
            "APP: entered"
            "APP_STDOUT: TOTAL_VIRTUAL=7FC00000"
            "CHECK: sysinfo_page_size PASS"
            "CHECK: sysinfo_granularity PASS"
            "CHECK: sysinfo_addresses PASS"
            "CHECK: sysinfo_processor PASS"
            "CHECK: memstatus_length PASS"
            "CHECK: memstatus_consistent PASS"
            "CHECK: memstatus_tracks PASS"
            "CHECK: stack_balance PASS"
            "CHECK: memstatus_total PASS"
            "CHECK: memstatus_avail PASS"
            "CHECK: memstatus_virtual PASS"
            "CHECK: process_space PASS"
            "CHECK: space_destroyed PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # A committed page with no access is not present, so reading it faults
    # (ADR-055): a page fault, on a read from ring 3, of a page that is not
    # present, in the private arena. The fault ends that program and nothing
    # else, so a second program then runs to its own exit in the same boot,
    # and every frame of the first has come back in between (ADR-058).
    forever95_add_qemu_test(
        NAME mm.noaccess_fault
        SUITE process.fault_then_run
        APP "${FOREVER95_APP_NOACCESS_FIXTURE}"
        NEXT_APP "${FOREVER95_APP_FIXTURE}"
        LABELS "mm;process"
        EXPECT
            "APP: entered"
            "USER_EXCEPTION: pid=1 tid="
            " vector=0E eip="
            " error=00000004 cr2="
            "access=read present=0 cpl=3 region=private"
            "PROCESS_EXIT: pid=1 reason=exception code=C0000005"
            "CHECK: next_program_found PASS"
            "CHECK: first_faulted PASS"
            "CHECK: fault_reclaimed PASS"
            "APP_STDOUT: FOREVER95-DATA-MARKER"
            "APP_EXIT: 42"
            "CHECK: next_new_pid PASS"
            "CHECK: good_after_fault PASS"
            "CHECK: space_destroyed PASS"
            "TEST_RESULT: PASS"
        REJECT
            "CPU_EXCEPTION:"
            "PANIC:"
            "FAIL_REASON:")

    # M12: SEH registration as compiled code does it, through FS. The chain head
    # is printed before and after, and the filter's two diagnostics are matched
    # separately, so a filter that ignored its argument cannot pass. A CPU
    # exception here would mean the registration itself had faulted.
    forever95_add_qemu_test(
        NAME k32.seh
        APP "${FOREVER95_APP_SEH_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.seh"
            "APP: entered"
            "APP: unhandled_exception code=C0000005"
            "APP: unhandled_exception no_record"
            "APP_STDOUT: SEH=FFFFFFFF"
            "APP_STDOUT: SEH-AFTER=FFFFFFFF"
            "CHECK: fs_initial PASS"
            "CHECK: seh_push PASS"
            "CHECK: seh_restore PASS"
            "CHECK: stack_bounds PASS"
            "CHECK: last_error_slot PASS"
            "CHECK: unhandled_filter PASS"
            "CHECK: stack_balance PASS"
            "CHECK: kernel_stack_restored PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-247: RaiseException offered to the program's own frames in its ring.
    # What each handler was handed, where execution goes on, the order frames
    # are asked in and a nested exception are the program's own checks.
    forever95_add_qemu_test(
        NAME k32.seh_dispatch
        APP "${FOREVER95_APP_SEH_DISPATCH_FIXTURE}"
        LABELS "win32"
        ALSO_CPU 486
        EXPECT
            "APP: entered"
            "CHECK: record PASS"
            "CHECK: context PASS"
            "CHECK: return PASS"
            "CHECK: resume PASS"
            "CHECK: search_order PASS"
            "CHECK: nested PASS"
            "CHECK: arguments PASS"
            "CHECK: chain_kept PASS"
            "CHECK: stack_balance PASS"
            "CHECK: kernel_stack_restored PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "USER_EXCEPTION:"
            "APP: fault"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-263: the frames Windows 95's dispatch refuses, one case a program,
    # each ending with 1 when ours did as Windows 95's does: a frame in
    # static data sees only the refusal, 0xC0000027; a newer frame above an
    # older one sees the refusal once it passed the exception on, and the
    # older never hears of it; a frame two bytes off a word boundary is
    # offered the exception all the same.
    foreach(frames_case IN LISTS seh_frame_cases)
        forever95_add_qemu_test(
            NAME k32.seh_frame_${frames_case}
            SUITE k32.exitprocess
            APP "${FOREVER95_APP_SEH_FRAME_${frames_case}_FIXTURE}"
            LABELS "win32"
            EXPECT
                "APP: entered"
                "APP_EXIT: 1"
                "CHECK: exit_code PASS"
                "TEST_RESULT: PASS"
            REJECT
                "USER_EXCEPTION:"
                "PANIC:"
                "CPU_EXCEPTION:")
    endforeach()

    # ADR-264: a handler's CONTEXT gone on from through the kernel, its
    # segment registers loaded and settled, and the flags no program may set
    # dropped.
    forever95_add_qemu_test(
        NAME k32.seh_continue
        APP "${FOREVER95_APP_SEH_CONTINUE_FIXTURE}"
        LABELS "win32"
        ALSO_CPU 486
        EXPECT
            "APP: entered"
            "CHECK: moved PASS"
            "CHECK: segments PASS"
            "CHECK: flags PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "USER_EXCEPTION:"
            "APP: fault"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-264: a CONTEXT naming the kernel's code selector ends the program at
    # the fault that selector is, where the return would have stopped the
    # machine.
    forever95_add_qemu_test(
        NAME k32.seh_continue_cs
        SUITE k32.exitprocess
        APP "${FOREVER95_APP_SEH_CONTINUE_CS_FIXTURE}"
        LABELS "win32;negative"
        EXPECT_FAILURE
        EXPECT
            "APP: entered"
            "USER_EXCEPTION: pid=1 tid="
            " vector=0D"
            " error=00000008"
            "PROCESS_EXIT: pid=1 reason=exception code=C0000005"
            "CHECK: exit_code FAIL"
        REJECT
            "TEST_RESULT: PASS"
            "APP_EXIT:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-247: RtlUnwind as __except calls it, through a frame that takes the
    # exception and goes on in its own function, and called directly: the
    # order frames hear the unwind in, its record and answer, an exit unwind,
    # the status codes a handler's mistakes raise, a collided unwind and a bad
    # target.
    forever95_add_qemu_test(
        NAME k32.seh_unwind
        APP "${FOREVER95_APP_SEH_UNWIND_FIXTURE}"
        LABELS "win32"
        ALSO_CPU 486
        EXPECT
            "APP: entered"
            "CHECK: order PASS"
            "CHECK: record PASS"
            "CHECK: return PASS"
            "CHECK: exit_unwind PASS"
            "CHECK: noncontinuable PASS"
            "CHECK: disposition PASS"
            "CHECK: collided PASS"
            "CHECK: target PASS"
            "CHECK: chain_kept PASS"
            "CHECK: stack_balance PASS"
            "CHECK: kernel_stack_restored PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "USER_EXCEPTION:"
            "APP: fault"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-247, ADR-263: the top-level filter shown an exception no frame took,
    # through KERNEL32's base frame: continued from where the context says,
    # then "execute handler", which ends the process with -1, as Windows 95
    # does.
    forever95_add_qemu_test(
        NAME k32.seh_filter
        SUITE k32.exitprocess
        APP "${FOREVER95_APP_SEH_FILTER_FIXTURE}"
        LABELS "win32;negative"
        EXPECT_FAILURE
        EXPECT
            "APP: entered"
            "APP_STDOUT: FILTER=continued"
            "APP_STDOUT: PREVIOUS=continuing"
            "APP_STDOUT: FILTER=ending"
            " raised code=E0005EC2"
            "PROCESS_EXIT: pid=1 reason=exception code=E0005EC2"
            "CHECK: exit_code FAIL"
        REJECT
            "APP_STDOUT: FILTER=not-ended"
            "APP_EXIT:"
            "TEST_RESULT: PASS"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-265: faults in ring 3 offered to the program's own frames, as
    # Windows 95 offers them, each gone on from past its instruction: a write
    # and a read of a reserved page, a division by zero, UD2, and INT 3, a
    # breakpoint after the instruction. Each fault's line is printed as it is
    # delivered.
    forever95_add_qemu_test(
        NAME process.fault_seh
        APP "${FOREVER95_APP_FAULT_SEH_FIXTURE}"
        LABELS "process"
        ALSO_CPU 486
        ALLOW_FAULTS "error=00000006" "error=00000004" "vector=00" "vector=06" "error=0000001A"
        EXPECT
            "APP: entered"
            "CHECK: fault_write PASS"
            "CHECK: fault_read PASS"
            "CHECK: fault_divide PASS"
            "CHECK: fault_invalid PASS"
            "CHECK: fault_context PASS"
            "CHECK: fault_breakpoint PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PROCESS_EXIT: pid=1 reason=exception"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-265: DebugBreak is KERNEL32's INT 3 and RET: a frame of the program's
    # takes the breakpoint just past the INT 3 and goes on, and DebugBreak
    # returns to its caller.
    forever95_add_qemu_test(
        NAME k32.debugbreak_seh
        SUITE k32.exitprocess
        APP "${FOREVER95_APP_DEBUGBREAK_SEH_FIXTURE}"
        LABELS "win32"
        ALLOW_FAULTS "error=0000001A"
        EXPECT
            "APP: entered"
            "APP_EXIT: 1"
            "CHECK: exit_code PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-266 (PROVISIONAL): a DLL's DllMain raises under LoadLibraryA, and
    # the program's frame takes the exception and goes on above the call the
    # kernel made into it. The attach can never finish, so the program's next
    # call into the kernel ends it, where it went on running on the
    # abandoned call's kernel stack.
    forever95_add_qemu_test(
        NAME k32.callback_unwind
        SUITE k32.exitprocess
        APP "${FOREVER95_APP_CALLBACK_UNWIND_FIXTURE}"
        LIBRARIES "${FOREVER95_RAISEDLL_FIXTURE}"
        LABELS "win32;negative"
        EXPECT_FAILURE
        EXPECT
            "APP: entered"
            "APP: fault callback unwound"
            "CHECK: exit_code FAIL"
        REJECT
            "APP_EXIT:"
            "TEST_RESULT: PASS"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-263: KERNEL32's base frame heads every thread's chain, a
    # CreateThread thread's too, and UnhandledExceptionFilter answers what
    # the program's filter answers, or "execute handler" when it passes.
    forever95_add_qemu_test(
        NAME k32.seh_top
        APP "${FOREVER95_APP_SEH_TOP_FIXTURE}"
        LABELS "win32"
        ALSO_CPU 486
        EXPECT
            "APP: entered"
            "APP: unhandled_exception code=E0005ED3"
            "CHECK: base_frame PASS"
            "CHECK: filter_continues PASS"
            "CHECK: filter_executes PASS"
            "CHECK: filter_passes PASS"
            "CHECK: thread_base_frame PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "USER_EXCEPTION:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-251: our WINSPOOL.DRV, a boot module loaded as a program's DLL,
    # answering each of MFC30's calls as Windows 95 does with no printer.
    forever95_add_qemu_test(
        NAME dll.winspool
        APP "${FOREVER95_APP_WINSPOOL_FIXTURE}"
        LIBRARIES "${FOREVER95_WINSPOOL_LIBRARY}"
        LABELS "dll;win32"
        EXPECT
            "APP: entered"
            "CHECK: open PASS"
            "CHECK: close_properties PASS"
            "CHECK: stack_balance PASS"
            "CHECK: enum PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "DLL_STUB:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-251: the printer-installing calls of our WINSPOOL.DRV, which Acrobat
    # Reader 3.01's installer imports and never calls: each answers a failure,
    # writes nothing, and says once that it was reached. DeletePrinter's line
    # is not asserted: DeletePrinterDriverA's begins with it.
    forever95_add_qemu_test(
        NAME dll.winspool_stubs
        APP "${FOREVER95_APP_WINSPOOL_STUBS_FIXTURE}"
        LIBRARIES "${FOREVER95_WINSPOOL_LIBRARY}"
        LABELS "dll;win32"
        EXPECT
            "APP: entered"
            "CHECK: stubs_failed PASS"
            "CHECK: stubs_unwritten PASS"
            "CHECK: stubs_stack_balance PASS"
            "DLL_STUB: WINSPOOL!AddPortA"
            "DLL_STUB: WINSPOOL!AddPrinterA"
            "DLL_STUB: WINSPOOL!AddPrinterDriverA"
            "DLL_STUB: WINSPOOL!DeletePrinterDriverA"
            "DLL_STUB: WINSPOOL!EnumPortsA"
            "DLL_STUB: WINSPOOL!EnumPrinterDriversA"
            "DLL_STUB: WINSPOOL!GetPrinterDriverDirectoryA"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-290: our VERSION.DLL reading version information from files on C:,
    # this program's own among them, as W2's Q102VER measured Windows 95's.
    forever95_build_pe_fixture(
        NAME app_version_info
        SOURCE app_version_info.c
        DEF kernel32_version_info.def
        LIBRARIES version_version_info.def
        RESOURCES app_version_info.rc
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_VERSION_INFO_FIXTURE)

    set(version_manifest "${CMAKE_CURRENT_BINARY_DIR}/disks/version.txt")
    file(WRITE "${version_manifest}"
         "dir VER\n"
         "file VER\\SELF.EXE ${FOREVER95_APP_VERSION_INFO_FIXTURE}\n"
         "file VER\\PLAIN.EXE ${FOREVER95_APP_WINSPOOL_FIXTURE}\n"
         "file VER\\NOTE.TXT ${CMAKE_CURRENT_SOURCE_DIR}/disks/programs_text.txt\n"
         "dir WINDOWS\n"
         "dir WINDOWS\\SYSTEM\n"
         "file WINDOWS\\SYSTEM\\VERSION.DLL ${FOREVER95_VERSION_LIBRARY}\n")
    forever95_build_disk(
        NAME version
        MANIFEST "${version_manifest}"
        FILES "${FOREVER95_APP_VERSION_INFO_FIXTURE}" "${FOREVER95_APP_WINSPOOL_FIXTURE}"
              "${CMAKE_CURRENT_SOURCE_DIR}/disks/programs_text.txt" "${FOREVER95_VERSION_LIBRARY}"
        OUT_VARIABLE FOREVER95_DISK_VERSION)

    forever95_add_qemu_test(
        NAME dll.version_info
        APP "${FOREVER95_APP_VERSION_INFO_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_VERSION}" "${FOREVER95_VERSION_LIBRARY}"
        LABELS "component;dll;win32"
        EXPECT
            "COMPONENT: fat ready"
            "CHECK: volume_offered PASS"
            "CHECK: version_size PASS"
            "CHECK: version_block PASS"
            "CHECK: version_query PASS"
            "CHECK: version_cut PASS"
            "CHECK: version_errors PASS"
            "CHECK: version_wide PASS"
            "CHECK: version_stack_balance PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "DLL_STUB:"
            "APP: fault"
            "PANIC:")

    # The same program over Windows 95's own USER32.DLL, USER.EXE and VER.DLL
    # (local): W2's sizes, the blocks' first bytes and six names' places.
    forever95_local_binary(version_w95_user32 "w16/acro3/w95sys/USER32.DLL"
        "4362e3011d1011fc118fa79bf1d565a63a94591ef543b9c73191e4b99220464f")
    forever95_local_binary(version_w95_user "w16/acro3/w95sys/USER.EXE"
        "fdc8161c09c1859ed338ef1a1ccadc27955be11788017ae70d43dfcbffe886b6")
    forever95_local_binary(version_w95_ver "w16/acro3/w95sys/VER.DLL"
        "dfaf0593cf657cab0c529133b28dcfc7b7bdbcfd30df5aa12c5dcba6509a7b07")
    if(version_w95_user32 AND version_w95_user AND version_w95_ver)
        set(version_w95_manifest "${CMAKE_CURRENT_BINARY_DIR}/disks/version_w95.txt")
        file(WRITE "${version_w95_manifest}"
             "dir W95\n"
             "file W95\\USER32.DLL ${version_w95_user32}\n"
             "file W95\\USER.EXE ${version_w95_user}\n"
             "file W95\\VER.DLL ${version_w95_ver}\n"
             "dir WINDOWS\n"
             "dir WINDOWS\\SYSTEM\n"
             "file WINDOWS\\SYSTEM\\VERSION.DLL ${FOREVER95_VERSION_LIBRARY}\n")
        forever95_build_disk(
            NAME version_w95
            MANIFEST "${version_w95_manifest}"
            FILES "${version_w95_user32}" "${version_w95_user}" "${version_w95_ver}"
                  "${FOREVER95_VERSION_LIBRARY}"
            OUT_VARIABLE version_w95_disk)
        forever95_add_qemu_test(
            NAME dll.version_w95
            APP "${FOREVER95_APP_VERSION_INFO_FIXTURE}"
            ARGS "/w95"
            SYSTEM c_drive
            LIBRARIES "${version_w95_disk}" "${FOREVER95_VERSION_LIBRARY}"
            LABELS "component;dll;win32;local"
            EXPECT
                "CHECK: volume_offered PASS"
                "CHECK: version_w95_sizes PASS"
                "CHECK: version_w95_heads PASS"
                "CHECK: version_w95_places PASS"
                "CHECK: volumes_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "PE_ERROR:"
                "DLL_STUB:"
                "APP: fault"
                "PANIC:")
    endif()

    # ADR-251: a stub of our own ring-3 system DLLs logs its name through the
    # private call, and the program goes on.
    forever95_add_qemu_test(
        NAME k32.dll_stub
        SUITE k32.exitprocess
        APP "${FOREVER95_APP_DLL_STUB_FIXTURE}"
        LABELS "win32"
        EXPECT
            "APP: entered"
            "DLL_STUB: TEST!SomeStub"
            "DLL_STUB: TEST!Forged??CHECK: forged_line PASS"
            "APP_EXIT: 0"
            "CHECK: exit_code PASS"
            "TEST_RESULT: PASS"
        REJECT
            "\nCHECK: forged_line"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-247: every frame passes the exception on, each heard newest first,
    # then the top-level filter, and the process then ends as unhandled with
    # the code it raised.
    forever95_add_qemu_test(
        NAME k32.seh_unhandled
        SUITE k32.exitprocess
        APP "${FOREVER95_APP_SEH_UNHANDLED_FIXTURE}"
        LABELS "win32;negative"
        EXPECT_FAILURE
        EXPECT
            "APP: entered"
            "APP_STDOUT: OFFERED=inner"
            "APP_STDOUT: OFFERED=outer"
            "APP_STDOUT: OFFERED=filter"
            "USER_EXCEPTION: pid=1 tid="
            " raised code=E0005EB7"
            "PROCESS_EXIT: pid=1 reason=exception code=E0005EB7"
            "CHECK: exit_code FAIL"
        REJECT
            "TEST_RESULT: PASS"
            "APP_EXIT:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # TG13: KERNEL32 called through the thunks the program finds itself in the
    # image at 0xBFF70000, so every call crosses the syscall gate. The line it
    # writes is asserted here; what each call returned, and what it left of
    # the caller's registers and stack, the program judges and reports.
    forever95_add_qemu_test(
        NAME k32.syscall
        ALSO_CPU 486
        APP "${FOREVER95_APP_SYSCALL_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.syscall"
            "CHECK: syscall_gate_dpl PASS"
            "APP: entered"
            "APP_STDOUT: SYSCALL-THUNKS${FOREVER95_CR}"
            "CHECK: k32_image_found PASS"
            "CHECK: syscall_result PASS"
            "CHECK: syscall_preserves PASS"
            "CHECK: syscall_write PASS"
            "CHECK: syscall_last_error PASS"
            "CHECK: set_last_error PASS"
            "CHECK: yield_alone PASS"
            "CHECK: stack_balance PASS"
            "CHECK: syscalls_dispatched PASS"
            "CHECK: kernel_stack_restored PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # An ID nothing answers to stops the program, whether it is past the end
    # of KERNEL32's functions or in a namespace with none (0x6000: USER32,
    # GDI32, SHELL32, COMDLG32 and ADVAPI32 own the five before it), COMDLG32's
    # included, which its synthetic DLL's FindTextA once entered at 0x4003 and
    # nothing does since the DLL is ring 3 code (ADR-237). So does the startup
    # code's callback return when the kernel made no call into the program:
    # there is nothing to go back to. So does a native component's call
    # (0xE000, ADR-176), which no Win32 program may make. Returning from the
    # gate would let the program exit normally, so APP_EXIT: fails all five.
    foreach(variant IN ITEMS bad_id bad_namespace retired_namespace stray_return component_call)
        if(variant STREQUAL "bad_id")
            set(fixture "${FOREVER95_APP_SYSCALL_BAD_ID_FIXTURE}")
            set(reason "APP: fault syscall 00000FFF")
        elseif(variant STREQUAL "stray_return")
            set(fixture "${FOREVER95_APP_SYSCALL_STRAY_RETURN_FIXTURE}")
            set(reason "APP: fault syscall 0000F001")
        elseif(variant STREQUAL "component_call")
            set(fixture "${FOREVER95_APP_SYSCALL_COMPONENT_CALL_FIXTURE}")
            set(reason "APP: fault syscall 0000E000")
        elseif(variant STREQUAL "retired_namespace")
            set(fixture "${FOREVER95_APP_SYSCALL_RETIRED_NAMESPACE_FIXTURE}")
            set(reason "APP: fault syscall 00004003")
        else()
            set(fixture "${FOREVER95_APP_SYSCALL_BAD_NAMESPACE_FIXTURE}")
            set(reason "APP: fault syscall 00006000")
        endif()

        forever95_add_qemu_test(
            NAME k32.syscall_${variant}
            SUITE k32.syscall
            APP "${fixture}"
            LABELS "win32;negative"
            EXPECT_FAILURE
            EXPECT
                "APP: entered"
                "${reason}"
            REJECT
                "TEST_RESULT: PASS"
                "APP_EXIT:"
                "PANIC:"
                "CPU_EXCEPTION:")
    endforeach()

    # The M5 mapping fixture writes its marker and exits 42, and now that
    # GetStdHandle and WriteFile have bodies it can do so. It is a second,
    # independently written program reaching the log the same way, and its
    # marker has no newline, so the flush at termination is proven twice over.
    forever95_add_qemu_test(
        NAME k32.exitprocess_app
        SUITE k32.exitprocess
        APP "${FOREVER95_APP_FIXTURE}"
        LABELS "win32"
        EXPECT
            "APP: entered"
            "APP_STDOUT: FOREVER95-DATA-MARKER"
            "APP_EXIT: 42"
            "CHECK: exit_code PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "PANIC:"
            "CPU_EXCEPTION:")

    set(pe_map_defects
        "base_conflict|base-conflict|PREFERRED_BASE_UNAVAILABLE"
        "raw_outside_file|raw-outside-file|SECTION_OUTSIDE_FILE"
        "virtual_outside_image|virtual-outside-image|SECTION_OUTSIDE_IMAGE"
        "rva_overflow|rva-overflow|RVA_OVERFLOW")

    foreach(entry IN LISTS pe_map_defects)
        string(REPLACE "|" ";" fields "${entry}")
        list(GET fields 0 defect_name)
        list(GET fields 1 defect_id)
        list(GET fields 2 defect_error)

        forever95_add_pe_defect("${defect_name}" "${defect_id}" defect_file)

        forever95_add_qemu_test(
            NAME pe.map_${defect_name}
            SUITE pe.map
            APP "${defect_file}"
            LABELS "pe;negative"
            EXPECT_FAILURE
            EXPECT
                "PE_ERROR: ${defect_error}"
                "CHECK: image_mapped FAIL"
            REJECT
                "TEST_RESULT: PASS"
                "CHECK: section_text PASS")
    endforeach()
endif()

# M14 and M15 run what Visual C++ 2.0 itself linked inside Windows 95, so
# nothing here is compiled and nothing needs the fixture toolchain. The bytes
# are pinned by hash (ADR-038); tests/historical/README.md records where they
# came from and what they do.
forever95_local_binary(FOREVER95_VC2_EMPTY_MAIN
    "apps/w95t/C13EMPTY.EXE"
    "a39c69538155e06b1e9ff6b4f1d66e8a46edb46908a86cde53dbdc234c7ee28e")

# M14: an empty main() through the whole CRT and out through ExitProcess. The
# import lines are asserted from this file's own copy of the list, as for M13.
if(FOREVER95_VC2_EMPTY_MAIN)
    forever95_add_qemu_test(
        NAME crt.vc2.empty_main
        APP "${FOREVER95_VC2_EMPTY_MAIN}"
        LABELS "crt;historical;local"
        EXPECT
            "TEST_BEGIN: crt.vc2.empty_main"
            "IMPORT: KERNEL32.DLL!GetCPInfo"
            "IMPORT: KERNEL32.DLL!GetCommandLineA"
            "IMPORT: KERNEL32.DLL!GetVersion"
            "IMPORT: KERNEL32.DLL!ExitProcess"
            "IMPORT: KERNEL32.DLL!RtlUnwind"
            "IMPORT: KERNEL32.DLL!UnhandledExceptionFilter"
            "IMPORT: KERNEL32.DLL!GetModuleFileNameA"
            "IMPORT: KERNEL32.DLL!GetACP"
            "IMPORT: KERNEL32.DLL!GetOEMCP"
            "IMPORT: KERNEL32.DLL!GetEnvironmentStrings"
            "IMPORT: KERNEL32.DLL!GetStdHandle"
            "IMPORT: KERNEL32.DLL!GetFileType"
            "IMPORT: KERNEL32.DLL!GetStartupInfoA"
            "IMPORT: KERNEL32.DLL!VirtualFree"
            "IMPORT: KERNEL32.DLL!VirtualAlloc"
            "IMPORT: KERNEL32.DLL!WriteFile"
            "IMPORT: KERNEL32.DLL!GetLastError"
            "CHECK: crt_import_set PASS"
            "APP: entered"
            "CHECK: iat_no_kernel_text PASS"
            "CHECK: via_syscall_gate PASS"
            "CHECK: kernel_stack_restored PASS"
            "APP_EXIT: 0"
            "CHECK: exit_code PASS"
            "CHECK: crt_heap_reserved PASS"
            "CHECK: process_space PASS"
            "CHECK: space_destroyed PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP_STDOUT:"
            "PE_ERROR:"
            "IMPORT_ERROR:"
            "K32_UNIMPLEMENTED:"
            "APP: fault"
            "PANIC:"
            "CPU_EXCEPTION:")
endif()

forever95_local_binary(FOREVER95_VC2_HELLO
    "apps/w95t/C14HELLO.EXE"
    "ac4ac2608d61d7f11a406fae93d306e53cf27983699ee76936c8ea0372807bfa")

# M15: printf("Hello from VC2\n") through the whole of stdio. The CR is the
# CRT's own text-mode translation of the newline, done before WriteFile, and
# the device passes it through untouched (ADR-028). It is asserted without the
# LF after it: CMake reads a CR LF pair in a test argument back as a lone LF,
# so the pair could never match. The five names beyond the seventeen resolve
# and are never called.
if(FOREVER95_VC2_HELLO)
    forever95_add_qemu_test(
        NAME crt.vc2.hello
        ALSO_CPU 486
        APP "${FOREVER95_VC2_HELLO}"
        LABELS "crt;historical;local"
        EXPECT
            "TEST_BEGIN: crt.vc2.hello"
            "IMPORT: KERNEL32.DLL!GetCPInfo"
            "IMPORT: KERNEL32.DLL!GetCommandLineA"
            "IMPORT: KERNEL32.DLL!GetVersion"
            "IMPORT: KERNEL32.DLL!ExitProcess"
            "IMPORT: KERNEL32.DLL!RtlUnwind"
            "IMPORT: KERNEL32.DLL!UnhandledExceptionFilter"
            "IMPORT: KERNEL32.DLL!GetModuleFileNameA"
            "IMPORT: KERNEL32.DLL!GetACP"
            "IMPORT: KERNEL32.DLL!GetOEMCP"
            "IMPORT: KERNEL32.DLL!GetEnvironmentStrings"
            "IMPORT: KERNEL32.DLL!GetStdHandle"
            "IMPORT: KERNEL32.DLL!GetFileType"
            "IMPORT: KERNEL32.DLL!GetStartupInfoA"
            "IMPORT: KERNEL32.DLL!VirtualFree"
            "IMPORT: KERNEL32.DLL!VirtualAlloc"
            "IMPORT: KERNEL32.DLL!WriteFile"
            "IMPORT: KERNEL32.DLL!GetLastError"
            "IMPORT: KERNEL32.DLL!WideCharToMultiByte"
            "IMPORT: KERNEL32.DLL!FlushFileBuffers"
            "IMPORT: KERNEL32.DLL!SetFilePointer"
            "IMPORT: KERNEL32.DLL!SetStdHandle"
            "IMPORT: KERNEL32.DLL!CloseHandle"
            "CHECK: crt_import_set PASS"
            "APP: entered"
            "APP_STDOUT: Hello from VC2${FOREVER95_CR}"
            "CHECK: iat_no_kernel_text PASS"
            "CHECK: via_syscall_gate PASS"
            "CHECK: kernel_stack_restored PASS"
            "APP_EXIT: 0"
            "CHECK: exit_code PASS"
            "CHECK: crt_heap_reserved PASS"
            "CHECK: process_space PASS"
            "CHECK: space_destroyed PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "IMPORT_ERROR:"
            "K32_UNIMPLEMENTED:"
            "APP: fault"
            "PANIC:"
            "CPU_EXCEPTION:")
endif()

# An ordinary program, for the tests that only need one: it prints a line and
# exits 0. No C runtime is linked into it.
forever95_historical_binary(FOREVER95_PLAIN_APP
    "w95tests/REF/OSR2/BIN/P12LERR.EXE"
    "2f2a9176a58b37f6ec436f9de56b392b4b0bc58e1c9ca919a3bd08a5565d8b7f")

# M18 with the DLLs and programs Visual C++ 2.0 linked inside Windows 95
# (ADR-038). They print their own W95T verdict, which is asserted whole. Every
# value in it is one this kernel reproduces, the moved DLL's address included:
# the lowest free 64 KiB slot above the program, where Windows 95 put it too
# (ADR-054).
#
# Since TG13 every KERNEL32 slot in the program's import table and in each
# DLL's holds a thunk at 0xBFF70000, and each run has to have crossed the
# syscall gate to get anything done.
set(FOREVER95_VC2_DLL_REJECT
    "|FAIL|"
    "PE_ERROR:"
    "K32_UNIMPLEMENTED:"
    "APP: fault"
    "PANIC:"
    "CPU_EXCEPTION:")

forever95_historical_binary(FOREVER95_VC2_D01IMPL
    "w95tests/REF/OSR2/BIN/D01IMPL.EXE"
    "5cf3fb559312dea293af2eb37a1bb3e2b6f8da7a4b4f3e3084423cf1e0595ea4")
forever95_historical_binary(FOREVER95_VC2_D01LIB
    "w95tests/REF/OSR2/BIN/D01LIB.DLL"
    "885af3a4f6bbb1e01cb855e3c327445634d9a2d01828791708b77775ed2a8ca4")

forever95_add_qemu_test(
    NAME dll.vc2.implicit
    APP "${FOREVER95_VC2_D01IMPL}"
    LIBRARIES "${FOREVER95_VC2_D01LIB}"
    LABELS "dll;historical"
    EXPECT
        "IMPORT: D01LIB.DLL!D01Add"
        "IMPORT: KERNEL32.DLL!WriteFile"
        "CHECK: dll_import_set PASS"
        "APP_STDOUT: W95T|D01IMPL|PASS"
        "CHECK: kernel_stack_restored PASS"
        "CHECK: iat_no_kernel_text PASS"
        "CHECK: via_syscall_gate PASS"
        "APP_EXIT: 0"
        "CHECK: exit_code PASS"
        "CHECK: process_space PASS"
        "CHECK: space_destroyed PASS"
        "TEST_RESULT: PASS"
    REJECT ${FOREVER95_VC2_DLL_REJECT})

forever95_historical_binary(FOREVER95_VC2_D05DATA
    "w95tests/REF/OSR2/BIN/D05DATA.EXE"
    "2a18720802690861add129503eb885a57d40d187df66bd38815c8eb1c0433186")
forever95_historical_binary(FOREVER95_VC2_D05LIB
    "w95tests/REF/OSR2/BIN/D05LIB.DLL"
    "75d7f5ab756e29b5f00d22dde9b612af858bb4de7afe0ce1d7b2e66a1c52be55")

forever95_add_qemu_test(
    NAME dll.vc2.data
    APP "${FOREVER95_VC2_D05DATA}"
    LIBRARIES "${FOREVER95_VC2_D05LIB}"
    LABELS "dll;historical"
    EXPECT
        "IMPORT: D05LIB.DLL!D05Value"
        "CHECK: dll_import_set PASS"
        "APP_STDOUT: W95T|D05DATA|PASS|addr=0x10002000"
        "CHECK: iat_no_kernel_text PASS"
        "CHECK: via_syscall_gate PASS"
        "APP_EXIT: 0"
        "CHECK: exit_code PASS"
        "CHECK: process_space PASS"
        "CHECK: space_destroyed PASS"
        "TEST_RESULT: PASS"
    REJECT ${FOREVER95_VC2_DLL_REJECT})

forever95_historical_binary(FOREVER95_VC2_D13RELO
    "w95tests/REF/OSR2/BIN/D13RELO.EXE"
    "9b9f09709ca00f94ff06c411060bb6c30dc36bbef52f79dc35cf5e5af1d481e7")
forever95_historical_binary(FOREVER95_VC2_D13LIBA
    "w95tests/REF/OSR2/BIN/D13LIBA.DLL"
    "c8f45b7eebb79e16981f39b6f587e63f1d01720f303d6c480b7560853fc8783f")
forever95_historical_binary(FOREVER95_VC2_D13LIBB
    "w95tests/REF/OSR2/BIN/D13LIBB.DLL"
    "de2179d9df183be88ced206dd1f76eb168ae6244edc9aa182b40be82af9f5673")

forever95_add_qemu_test(
    NAME dll.vc2.relocated
    ALSO_CPU 486
    APP "${FOREVER95_VC2_D13RELO}"
    LIBRARIES "${FOREVER95_VC2_D13LIBA}" "${FOREVER95_VC2_D13LIBB}"
    LABELS "dll;historical"
    EXPECT
        "IMPORT: D13LIBA.DLL!D13ATag"
        "IMPORT: D13LIBB.DLL!D13BBase"
        "CHECK: dll_import_set PASS"
        "CHECK: dll_relocated PASS"
        "APP_STDOUT: W95T|D13RELO|PASS|base_a=0x10000000|base_b=0x00410000|moved=0x00410000|hdr_rebased=0|moved_hdr_base=0x10000000"
        "CHECK: iat_no_kernel_text PASS"
        "CHECK: via_syscall_gate PASS"
        "APP_EXIT: 0"
        "CHECK: exit_code PASS"
        "CHECK: process_space PASS"
        "CHECK: space_destroyed PASS"
        "TEST_RESULT: PASS"
    REJECT ${FOREVER95_VC2_DLL_REJECT})

forever95_historical_binary(FOREVER95_VC2_D02LOAD
    "w95tests/REF/OSR2/BIN/D02LOAD.EXE"
    "9dcd2ed4b097c3ac5444344fb21e34e62ea74af29361876c70cc64de0be163ed")
forever95_historical_binary(FOREVER95_VC2_D02LIB
    "w95tests/REF/OSR2/BIN/D02LIB.DLL"
    "b8dc5f83814e9f4c88ea8ff11d5fed54905ad0f3da3f743428c00b44c7fd6559")

forever95_add_qemu_test(
    NAME dll.vc2.explicit
    APP "${FOREVER95_VC2_D02LOAD}"
    LIBRARIES "${FOREVER95_VC2_D02LIB}"
    LABELS "dll;historical"
    EXPECT
        "IMPORT: KERNEL32.DLL!LoadLibraryA"
        "IMPORT: KERNEL32.DLL!FreeLibrary"
        "CHECK: dll_import_set PASS"
        "APP_STDOUT: W95T|D02LOAD|PASS|handle=0x10000000"
        "CHECK: iat_no_kernel_text PASS"
        "CHECK: via_syscall_gate PASS"
        "APP_EXIT: 0"
        "CHECK: exit_code PASS"
        "CHECK: process_space PASS"
        "CHECK: space_destroyed PASS"
        "CHECK: dll_unloaded PASS"
        "CHECK: memory_returned PASS"
        "TEST_RESULT: PASS"
    REJECT ${FOREVER95_VC2_DLL_REJECT})

forever95_historical_binary(FOREVER95_VC2_D06ATCH
    "w95tests/REF/OSR2/BIN/D06ATCH.EXE"
    "a5bb98836f36d13f22a12b8c9a95ad203392ed313baef6f6a1bfc4e5e13ff535")
forever95_historical_binary(FOREVER95_VC2_D06LIB
    "w95tests/REF/OSR2/BIN/D06LIB.DLL"
    "8032abbf83728c1bae87f20999c5da3c14e2737456a17e12c06a56cbf135a08b")

forever95_add_qemu_test(
    NAME dll.vc2.attach
    APP "${FOREVER95_VC2_D06ATCH}"
    LIBRARIES "${FOREVER95_VC2_D06LIB}"
    LABELS "dll;historical"
    EXPECT
        "CHECK: dll_import_set PASS"
        "APP_STDOUT: W95T|D06ATCH|PASS"
        "CHECK: iat_no_kernel_text PASS"
        "CHECK: via_syscall_gate PASS"
        "APP_EXIT: 0"
        "CHECK: exit_code PASS"
        "CHECK: process_space PASS"
        "CHECK: space_destroyed PASS"
        "CHECK: dll_unloaded PASS"
        "CHECK: memory_returned PASS"
        "TEST_RESULT: PASS"
    REJECT ${FOREVER95_VC2_DLL_REJECT})

# APP.EXE of every W95T test on a disk (forever95_add_w95t_test's DISK): it
# starts the probe from C:\W95T\OUT\BIN as TSTRUN does on the guest.
forever95_build_pe_fixture(
    NAME app_w95t_runner
    SOURCE app_w95t_runner.c
    DEF kernel32_w95t_runner.def
    PROFILE minimal
    OUT_VARIABLE FOREVER95_W95T_RUNNER)

# The same runner for the probes of the reference's copy B (forever95_add_w95t_test's
# SHELL, ADR-222): SHELL.EXE started before the probe and ended after it.
forever95_build_pe_fixture(
    NAME app_w95t_shell_runner
    SOURCE app_w95t_runner.c
    DEF kernel32_w95t_shell_runner.def
    LIBRARIES user32_w95t_shell_runner.def
    DEFINES RUNNER_SHELL
    PROFILE minimal
    OUT_VARIABLE FOREVER95_W95T_SHELL_RUNNER)

# The W95T console programs, each held to what it printed and returned on
# Windows 95 OSR2 (ADR-049).
forever95_add_w95t_test(P01EXIT
    "6a69af49887d5266666445a61034c503eaba0b6d632f22934bff3f4e5c53d47c")
forever95_add_w95t_test(P02WRITE
    "b48eb4fb7966fb30ffadf2e8bd24dd71a6541a1ec9f1e9000c8e01c8d3da61e1")
forever95_add_w95t_test(P03DATA
    "64d2fb5a4008313e7fd4c5498fce14bd3494a5680a183a407864115c2d06b381")
forever95_add_w95t_test(P04BSS
    "7f1ea563e8209c3d3138c18442fb9b916335b1ac883e25044cd4daeb3dc75a84")
forever95_add_w95t_test(P05RDATA
    "33bdabb7deb95a96e6e9fb04301743c2cfbf956299825ed86c5ac82e5e95d5c4")
forever95_add_w95t_test(P06STACK
    "9351961e53cb5e199008fd12618f9f888a44d5a3b6dc4a735561dab70062e2a8")

# The program's path is where Forever95 differs on purpose: every program is
# C:\APP.EXE. The arguments are the ones Windows 95 passed (ADR-071).
forever95_add_w95t_test(P07ARGS
    "8d5707deb351bd226c921715712e917f40b6449887bff6b5303c7b7af11fe3c2"
    LINES "W95T|P07ARGS|PASS|args=3|length=21|cmd=C:${FOREVER95_BACKSLASH}APP.EXE ALPHA BETA")
# The command line is 128 bytes with its NUL, so C:\APP.EXE, a space and 116
# argument bytes is the longest a program can be given, and one more byte is
# refused before the process exists rather than cut (ADR-071).
forever95_historical_binary(FOREVER95_W95T_P07ARGS "w95tests/REF/OSR2/BIN/P07ARGS.EXE"
    "8d5707deb351bd226c921715712e917f40b6449887bff6b5303c7b7af11fe3c2")
forever95_add_qemu_test(
    NAME process.command_line_longest
    SUITE w95t.run
    APP "${FOREVER95_W95T_P07ARGS}"
    ARGS "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
    LABELS "process"
    EXPECT
        "APP_STDOUT: W95T|P07ARGS|PASS|args=2|length=127|"
        "APP_EXIT: 0"
        "TEST_RESULT: PASS")
forever95_add_qemu_test(
    NAME process.command_line_too_long
    SUITE w95t.run
    APP "${FOREVER95_W95T_P07ARGS}"
    ARGS "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
    LABELS "process;negative"
    EXPECT_FAILURE
    EXPECT
        "SPAWN_ERROR: BAD_NAME"
        "TEST_RESULT: FAIL"
    REJECT
        "APP: entered")

forever95_add_w95t_test(P09MODUL
    "94175e654f0d3bd99a3427beda24c03a5a3042ce9a71517ae94bb10d849ac99e"
    LINES "W95T|P09MODUL|PASS|path=C:${FOREVER95_BACKSLASH}APP.EXE|base=0x00400000")

forever95_add_w95t_test(P10VERS
    "b883368a06dc9dcab054c10ad137a0da5f01fc1437004a7553d309d61c649f39")
forever95_add_w95t_test(P11INFO
    "fb8ed3e02f847ca736bbd62796a665c39f8c73cd07990e48592b8a03a811898a")
# How many variables a machine has set is a note about that machine, so only
# the verdict is held to Windows 95's.
forever95_add_w95t_test(P08ENV
    "63635e8375f12332697d231f11be5fb824c503d0e272ffc84a75f8c86741f88e"
    UNTIL "PASS|")
forever95_add_w95t_test(P12LERR
    "2f2a9176a58b37f6ec436f9de56b392b4b0bc58e1c9ca919a3bd08a5565d8b7f")
forever95_add_w95t_test(P13BASE
    "e9b57f162140d57b8148051ccdfd029179218c37d8e2cca99b295a7eaa9a6479")
# Windows 95 printed the TID it gave the worker; the value is the kernel's own
# here.
forever95_add_w95t_test(T01THRD
    "a8b5818fa20bffd6b980c6a6f92769acc3d6ce3d34aafacbc2cbe865b7afbcbb"
    UNTIL "tid=0x"
    ALSO_CPU 486)
forever95_add_w95t_test(C02MT
    "83ea44361c5eed1405aeda9f1d21acb03e4a99984091e0ea130539a6379fbbac"
    ALSO_CPU 486)
forever95_add_w95t_test(I01HELLO
    "70c2abb50b69b3bd7e6b3947b52cd16caa69926c49830a4db9d75e744fbf99c9")
forever95_add_w95t_test(I02ECHO
    "3d8f2278cb1e6b1dad6e4c0f2a19ab5584d83d89853d06e12f63d9ec62c0c24a"
    ALSO_CPU 486)
forever95_add_w95t_test(I03UPPER
    "20e0bb3c95d91bfb8c36841f66e24cf77c85cecf4fdf1f98ba10682ec19bb3b7")

# Where VirtualAlloc puts a reservation is placement policy, as where a moved
# DLL goes is for D13, so only the text before the address is held to Windows
# 95's.
forever95_add_w95t_test(M01VALL
    "b550cdb0cd77cc097029673b82746cfccfcdd46c6fce3b7d44cef32373f8c0fc"
    UNTIL "base=0x"
    ALSO_CPU 486)

forever95_add_w95t_test(M02VFREE
    "4cf3667d4d15b33388d85c1b1fc128d1f7693d370fbcc5f00603f9f3ffd8086d")
forever95_add_w95t_test(M03VPROT
    "f71043dad63fd85356559a966f4cb0b044dc76b62148d63e4ef561a2dfa6c021")
forever95_add_w95t_test(M04VQRY
    "489060a58d1a3f8a8347ee6b3e6a7915f7b3210a6cfc201a3ddb7ba38233620f"
    ALSO_CPU 486)
forever95_add_w95t_test(M05HEAP
    "a36492c0b7fcd35109148be27e70475241c736f5db506ac7845ae75e6c71c441"
    ALSO_CPU 486)
forever95_add_w95t_test(M07GLOB
    "ee941118a3c2dd7a36e6c1f9a43a4b874951e68f3d4c6b3e8789388927b72041"
    ALSO_CPU 486)
forever95_add_w95t_test(M08LOCL
    "213bb4eb7cadfd7601a5a06ee7fbe3a5ef4299be692c64f8629391ee72436898"
    ALSO_CPU 486)
# How much memory a machine has and uses is a note about that machine, so only
# the verdict is held to Windows 95's.
forever95_add_w95t_test(M09MEMST
    "9873acbb4de19db73365ccc95ef2cd42bcf3ab2c05983c0a3ebbae1c87b0086b"
    UNTIL "PASS|")
forever95_add_w95t_test(M20WORK
    "eec4f3917946f99e2ead352fa76d7259c3ad240da453ad945f85427201d3217f")
forever95_add_w95t_test(C01ML
    "9bbdb306b590ca72a99c72296a4b94991873bac23d93364d89d7c295532d67ec")
forever95_add_w95t_test(C04ARGV
    "cbbf465674c871d5d0f86e88f47c1f7eb84783373885fa42e33a315d579053c2"
    LINES
        "arg 0 = C:${FOREVER95_BACKSLASH}APP.EXE"
        "arg 1 = one"
        "arg 2 = two"
        "arg 3 = three"
        "W95T|C04ARGV|PASS|argc=4|a1=one|a2=two")
forever95_add_w95t_test(C05ENV
    "5f4d28650dcf1c11f17823215b9128031a5ce1c39f4955bca0807e286369ddad"
    ALSO_CPU 486)
# The process heap, Global and Local memory, MultiByteToWideChar and
# SetEnvironmentVariableA, held line for line to what Windows 95 answered
# (ADR-099, ADR-100). Where it put things is its own: its small blocks
# came from the last 64 KiB of the heap's reservation, so their offsets
# are 0x100000 higher there, and its Global heap and handle table lay
# elsewhere. Those lines, the bytes around each header and a freed
# block's list links are left out; every size, answer and last error is
# held.
forever95_add_w95t_test(Q17HEAP
    "e53d67270b0926cd46964862ce56eafb9a789d6bff7431f72cd8122a6eee2b15"
    REPLACE "|regions=4" "|regions=2"
            "off=0x00100" "off=0x00000"
            "a=0x00100" "a=0x00000" "b=0x00100" "b=0x00000" "c=0x00100" "c=0x00000"
    SKIP "\\|mouse\\|"
         "\\|(heap_region|alloc|reuse_same)\\|"
         "\\|(header|freed_header|big_header|gfixed_header|gmove_header)\\|"
         "\\|(gfixed|gfixed_empty|gfixed_realloc_moveable|lfixed|gmove|lmove)\\|"
         "\\|(gmove_entry|gmove_entry_locked|gmove_lock|lmove_lock)\\|"
    ALSO_CPU 486)

# The x87 a program's threads start with (Q59X87): the primary thread and
# a DLL's attach at 0x037F, CreateThread's threads at 0x027F. No thread
# tells a DLL it started or ended here (DLL_THREAD_ATTACH is not sent),
# so the probe's DLL-thread lines are left out.
forever95_add_w95t_test(Q59X87
    "1305e6567be8330cac42de893152f7b2abf211ae403bfc41d7169ef297f13d01"
    LIBRARIES Q59DLL.DLL
        "1b53ab80841e58646906548af34ae7248e349593d05cfc3a39a7cff688cd3397"
    SKIP "\\|dllthread\\|" "\\|at=dllthread\\|" "\\|mouse\\|"
    ALSO_CPU 486)

# Wrong pointers given to the heap and Global calls (Q17BAD), each in a child
# process of its own (T1), held line for line: the answers, the last errors,
# and how each child ended, case 12's heap written over included, which ends
# its child with 0xFFFFFFFF at the next allocation (ADR-099). GlobalFree hands
# back the stack address and the freed handle it was given, so those two are
# this kernel's own values: its stacks lie elsewhere, and a moveable handle is
# its slot's address plus 2 (ADR-100).
forever95_add_w95t_test(Q17BAD
    "be481127bbee9107473e370292648eccf6ea274dfdc9f96958126d3b646b8936"
    REPLACE "|name=gfree_stack|r=0x0063FE00|" "|name=gfree_stack|r=0x0055FFB8|"
            "|name=gfree_twice|r=0x0051004E|" "|name=gfree_twice|r=0x0056000E|"
    LABELS process
    TIMEOUT 30
    ALSO_CPU 486)

# Starting programs (Q54PROC, T1): WinExec and CreateProcessA, the handles and
# ids, waits, OpenProcess, TerminateProcess, CREATE_SUSPENDED and
# ResumeThread, and what a child is started with, held line for line, on the
# W95T disk (T10), started from C:\W95T\OUT\BIN in C:\W95T as TSTRUN starts
# it: it starts itself by a relative path, writes its inherited file into
# OUT, and finds REV.TXT there, read and refused as no program (193,
# ADR-200). The environment has 3 variables, not the guest session's 9. A
# child's lines and its parent's meet in one output in the order the
# scheduler ran them, on Windows 95 too: the suspended child's start stays
# where it is, so a child that ran before ResumeThread shows.
forever95_add_w95t_test(Q54PROC
    "08137b6d26d992d3ad920689eccde1add14597604233022c7fb2210a495202c4"
    DISK w95t
    REPLACE "|c_env|count=9|" "|c_env|count=3|"
            "|c_env|count=10|" "|c_env|count=4|"
    INTERLEAVED "\\|(child|c_start|c_pos|c_cmd|c_dir|c_env|c_write|c_type)\\|"
                "\\|(winexec\\|case=self|refused\\|case=relative|cmdonly|spawn\\|child=[12356]|running|resume_running)\\|"
    LABELS process
    TIMEOUT 40
    ALSO_CPU 486)

# Files and directories on C: (Q56DIR, T10), held line for line on the W95T
# disk, started in C:\W95T as TSTRUN starts it. Only this machine differs:
# - the reference machine had a CD-ROM as D:, so its drives were C: and D:
#   (mask 0xC) and D:'s type 5; here only C: is there;
# - its C: had another serial than the disks tools/disk_image.py makes;
# - after a rename of short.txt to itself, its rename to SHORT.TXT kept the
#   long name short.txt there, read as Windows 95's long-name tunnelling
#   (the name the first rename cached, given back to the SFN-only name made at
#   once), which is not modelled: here the name takes the case asked for, as
#   every rename of Q69NAME's cased lines did.
forever95_add_w95t_test(Q56DIR
    "ec16f81ee24cca6397b857a151a48295ac72fedd278cea7ab0fe1dba36a629bb"
    DISK w95t
    REPLACE "|drivesm|mask=0x0000000C|" "|drivesm|mask=0x00000004|"
            "|dtype|f=d|r=5|" "|dtype|f=d|r=1|"
            "|label=-|serial=0x3D551322" "|label=-|serial=0x19951108"
            "|ent|p=self_case|i=0|n=short.txt|" "|ent|p=self_case|i=0|n=SHORT.TXT|"
            "|ent|p=after|i=2|n=short.txt|" "|ent|p=after|i=2|n=SHORT.TXT|"
    LABELS win32)

# Files on C: (Q55FILE, T10): dispositions, sharing, I/O and seeks, locks,
# attributes, times and their conversions, information, NUL, held line for
# line on the W95T disk. Only this machine differs: the access date four
# lines read is the day the probe ran, and the volume's serial and the file's
# index are the disk's.
forever95_add_w95t_test(Q55FILE
    "2030014cca2c09a905d500c67f1875f83ef2bfac92663bc156be114c3977bb97"
    DISK w95t
    MASK "\\|ftime\\|f=(write_only|y1970|y1979|y2107)\\|k=a\\|.*$" "|ftime|f=\\1|k=a|today"
         "\\|bmachine\\|.*$" "|bmachine|machine"
    LABELS win32)

# Names on C: (Q69NAME, T10): wildcards over long names and aliases, how
# aliases are numbered and made of high-ANSI letters, the characters a name
# may not hold, slots and renames, a search while its directory changes or
# goes, the lengths each call takes, and the devices' names, held line for
# line on the W95T disk. Only this machine differs: the guest's root held its
# own files and directories, and a device a search found had garbage in its
# size field there.
forever95_add_w95t_test(Q69NAME
    "ffe321b2e86872945a04fc70e6ef7bd6cdb313eea281b5fdb5eb658e3652265a"
    DISK w95t
    REPLACE "|root|ok=1|err=keep|dots=0|vol=0|hid=1|sys=1" "|root|ok=1|err=keep|dots=0|vol=0|hid=0|sys=0"
            "|rootm|n=24|dirs=6|hid=12|sys=6" "|rootm|n=1|dirs=1|hid=0|sys=0"
            "|rootn|n1=SUHDLOG.DAT|n2=CONFIG.WIN|n3=BOOTLOG.TXT" "|rootn|n1=W95T|n2=-|n3=-"
    MASK "(\\|dvn\\|.*\\|a=0x00000040)\\|sz=[0-9]+$" "\\1|sz=*"
    LABELS win32)

# The file calls Q70FIO measured (T10b): _lopen's sharing and _lcreat,
# OpenFile and its OFSTRUCT, _hread and _hwrite, NUL, the times, the open
# flags, duplicates and inherited handles, the temporary files' calls,
# SearchPathA, the Windows and system directories, the times a close stamps,
# and the files of a running program and of a loaded DLL (ADR-200), on the
# W95T disk with a C:\WINDOWS, started from C:\W95T\OUT\BIN with Q59DLL.DLL
# beside it. Replaced: UnmapViewOfFile's answer, a pointer of Windows 95's
# own where TRUE is answered here, as in Q42SYS, and what Windows 95 left in
# five OFSTRUCTs after a success, which nothing here models. Masked: the
# number a temporary file takes when given none; whether the close of a
# CREATE_ALWAYS made right after the file lands in the even second its make
# rounded up to or the one before; and whether a file made again at once
# after its name was freed lands in its first's even second or the next,
# which the run's own second decides in both, as it did there.
forever95_add_w95t_test(Q70FIO
    "07f53d373da3b04fb48079d11aa1cd3f1a4b1233b2b6af5a5793df976787bef8"
    DISK w95t_windows
    LIBRARIES Q59DLL.DLL
        "1b53ab80841e58646906548af34ae7248e349593d05cfc3a39a7cff688cd3397"
    REPLACE "|ans|f=unmap|r=-2124385956|" "|ans|f=unmap|r=1|"
            "|of|c=read|hf=set|err=keep|cb=136|fixed=1|ec=2" "|of|c=read|hf=set|err=keep|cb=136|fixed=1|ec=0"
            "|of|c=excl|hf=set|err=keep|cb=136|fixed=1|ec=2" "|of|c=excl|hf=set|err=keep|cb=136|fixed=1|ec=0"
            "|of|c=create|hf=set|err=keep|cb=136|fixed=1|ec=32"
            "|of|c=create|hf=set|err=keep|cb=136|fixed=1|ec=0"
            "|of|c=create_rw|hf=set|err=keep|cb=136|fixed=1|ec=30655"
            "|of|c=create_rw|hf=set|err=keep|cb=136|fixed=1|ec=0"
            "|of|c=delete|hf=set|err=keep|cb=136|fixed=247|ec=0"
            "|of|c=delete|hf=set|err=keep|cb=136|fixed=1|ec=0"
    MASK "(\\|tfm\\|c=[a-z_]+\\|r=)0x[0-9A-F]+(\\|t=Q70)[0-9A-F]+[.]TMP" "\\1*\\2*.TMP"
         "(\\|stamp\\|f=always\\|c=same\\|a=same\\|w=)(older|same)$" "\\1not-newer"
         "(\\|stamp\\|f=tunnel_(delete|long|rename)\\|c=newer\\|a=same\\|w=)(same|newer)$"
         "\\1not-older"
    LABELS win32)

# INI files (Q71INI, ADR-191): Windows 95's reading and writing of them byte
# for byte, its one-file cache, names against the Windows and the current
# directory, and files past 64 KB, on the W95T disk with a C:\WINDOWS. One
# line differs, and not for the profile calls: Windows 95 left the write time
# of a file written again, its size kept, 2.1 s after its time was set back,
# where our FAT server stamps the close (ADR-179).
forever95_add_w95t_test(Q71INI
    "537e7da5784b30cad67b60a181f23b269616d323a2b13a33cdc7bff9c487210e"
    DISK w95t_windows
    TIMEOUT 60
    REPLACE "|behind|f=same_size_new_time|n=10|timed=0|w=same"
            "|behind|f=same_size_new_time|n=10|timed=0|w=moved"
    LABELS win32)

# Mappings of files (Q74MAP, ADR-201): a page filled at its first use, a
# view's writes kept until its flush, its unmap or its process's end and
# never at the mapping's close, the file a mapping holds after its handle's
# close, and the offsets, protections and VirtualQuery of views, on the W95T
# disk. Replaced: Windows 95 kept the file a mapping wrote open until its
# shutdown, so the probe's cleanup could not delete it.
forever95_add_w95t_test(Q74MAP
    "5717b3b3a4f9caeb7680c9d772723bbb7d7d9da17381fcaa3c0713d74c115e94"
    DISK w95t
    REPLACE "|cleanup|gone=0" "|cleanup|gone=1"
    LABELS win32)

# File times only a wait shows (Q76STAMP, ADR-205): a file made stamped the
# even second after its close, a close after a flush stamping again,
# CREATE_ALWAYS keeping all three times while open, the access dated at
# every handle's close, a duplicate's too, and no tunnelling of long names or
# creation times, on the W95T disk. Replaced: the alias made again after a
# rename-away, which Windows 95 gave a long name spelt as itself and nothing
# here models. Masked: the run's own seconds, and whether the CREATE_ALWAYS
# closed 2.1 s after its make stamps the even second the make rounded up to
# or the next, which the run's own second decides, as it did there.
forever95_add_w95t_test(Q76STAMP
    "69e3255b641a3bef3b4205f72db29d247e984cf4f1b9f2db6bb69508cbd5ea09"
    DISK w95t
    TIMEOUT 90
    REPLACE "|alt=Q76NOW~2.TXT|" "|alt=-|"
            "|alt=Q76LAT~2.TXT|" "|alt=-|"
    MASK "(\\|nowm\\|k=[0-9]+)\\|.*$" "\\1|machine"
         "(\\|al\\|k=closed\\|c=same\\|a=same\\|w=)(same|newer)\\|" "\\1not-older|"
    LABELS win32)

# Files and devices as Q75FIO2 measured them (ADR-204): DosDateTimeToFileTime
# carrying its fields, NUL's position and its answers, COM1 and LPT1 and the
# ports the machine lacks, locks of every shape, unbuffered offsets,
# OpenFile's stamp in OFSTRUCT, GetTempFileNameA's numbers, CON's names and
# modes, and a child's console, on the W95T disk. Replaced: what Windows 95
# left in its OFSTRUCTs, the error words after a success and OF_DELETE's
# fFixedDisk and Reserved words, which nothing here models (as in Q70FIO).
# Masked: the size a search gives a port the machine lacks, garbage there;
# the temporary numbers' ticks; and the last error AllocConsole and
# FreeConsole leave, which differed between Windows 95's own runs.
forever95_add_w95t_test(Q75FIO2
    "13b3ef116bc32e8cce35aaab68aaeb348fc71785df451d92733cadf673406c38"
    DISK w95t
    TIMEOUT 60
    REPLACE "|ec=28416" "|ec=0"
            "|fixed=0|ec=0" "|fixed=1|ec=0"
            "|r1=0x00002E66|r2=0x00006164|len=22|tail=0" "|r1=fill|r2=fill|len=22|tail=0"
            "|r1=0x00002E66|r2=0x00006164|len=22|tail=105"
            "|r1=0x00000000|r2=0x00000000|len=22|tail=105"
    MASK "(\\|portn\\|.*\\|sz=)[0-9]+$" "\\1garbage"
         "(\\|tnm\\|c=[a-z]+)\\|.*$" "\\1|machine"
         "(\\|(alloc|free)\\|c=own\\|r=1\\|err=)(0|keep)$" "\\1unsettled"
    LABELS win32)

# INI files as Q78PROF measured them (ADR-191): the cache written back by
# another file's call and half a second after a change, a child's change, a
# file changed behind the cache, section lists at every size, the cut at
# 65,501 bytes and writes past it, WritePrivateProfileSectionA's text, loaded
# lines made Windows 95's way, values written with leading blanks, comments,
# and "[]", on the W95T disk with a C:\WINDOWS. Replaced: what it says of
# SYSTEM.DAT and USER.DAT, which this system has not (the registry is kept
# in C:\WINDOWS as REGEDIT4 text, ADR-192). Masked: the times taken, the two
# files' times and sizes, and whether a child's change is in the file at the
# moment its parent's wait for it returns, which differed between Windows
# 95's own runs.
forever95_add_w95t_test(Q78PROF
    "812f46c401cad6cda46e054164786862453bfaced8e0fd616d5ea4a4f7a46294"
    DISK w95t_windows
    TIMEOUT 60
    REPLACE "|rattr|sys=0x00000027|usr=0x00000027|sysf=1|usrf=1"
            "|rattr|sys=0xFFFFFFFF|usr=0xFFFFFFFF|sysf=0|usrf=0"
            "|rtime|s=before|sys=same|usr=same|" "|rtime|s=before|sys=none|usr=none|"
            "|rtime|s=set|sys=same|usr=same|" "|rtime|s=set|sys=none|usr=none|"
            "|rtime|s=fl_cu|sys=same|usr=moved|" "|rtime|s=fl_cu|sys=none|usr=none|"
            "|rtime|s=fl_lm|sys=moved|usr=same|" "|rtime|s=fl_lm|sys=none|usr=none|"
            "|rtime|s=wait5|sys=same|usr=same|" "|rtime|s=wait5|sys=none|usr=none|"
            "|rtime|s=gone|sys=moved|usr=moved|" "|rtime|s=gone|sys=none|usr=none|"
    MASK "(\\|(rtimem|rsizem)\\|s=[a-z_0-9]+)\\|.*$" "\\1|machine"
         "(\\|(tpollm\\|polls=1|tm\\|p=[a-z]+|timem|rflushm\\|f=[a-z_]+)\\|ms=)[0-9]+$" "\\1*"
         "(\\|rawk\\|s=k_after_exit\\|ok=1\\|)size=[0-9]+\\|k=[a-z0-9]+$" "\\1unsettled"
    LABELS win32)

# Programs and DLLs as files on C: (Q73LOAD, ADR-200): where a bare name is
# found by CreateProcessA, WinExec and LoadLibraryA, each round naming the
# copy that ran until none is left, and where a program's imports are looked
# for, on the W95T disk with a C:\WINDOWS, Q73DLL.DLL and Q73IMP.EXE beside the
# probe in C:\W95T\OUT\BIN.
forever95_add_w95t_test(Q73LOAD
    "25034114a095f65303b094ccca7c864fea7d218f2ccc698fe82de1ba1b7e1152"
    DISK w95t_windows
    LIBRARIES Q73DLL.DLL "c4bb6084956e14eb0bdf5a3b7b3cf132e511fc244399263e191ae9a0dc34326d"
              Q73IMP.EXE "1d75f356d4babc5252abd95bb09de6c0e9ba22f59f81ce07aa674f6663b02014"
    TIMEOUT 60
    LABELS "win32;process")

# What a program and a DLL started from C: are called and which files they
# hold (Q73NAME, Q73LOAD.EXE /names, ADR-200), on the same disk.
forever95_add_w95t_test(Q73NAME
    "25034114a095f65303b094ccca7c864fea7d218f2ccc698fe82de1ba1b7e1152"
    DISK w95t_windows
    LIBRARIES Q73DLL.DLL "c4bb6084956e14eb0bdf5a3b7b3cf132e511fc244399263e191ae9a0dc34326d"
              Q73IMP.EXE "1d75f356d4babc5252abd95bb09de6c0e9ba22f59f81ce07aa674f6663b02014"
    TIMEOUT 60
    LABELS "win32;process")

# A second drive (Q72FLOP, ADR-195): a FAT12 D: in the primary slave, as
# HOST/DISK2.SH made the reference machine's, beside the W95T C:. Its type,
# volume and free space, names relative to each drive, aliases and long names
# in KEEP and the times set on them, names too long, a disk and a root filled
# until they refuse. Only the machine differs: its drives counted the CD-ROM
# at E:, and the run took the time it took.
forever95_add_w95t_test(Q72FLOP
    "29c33d65df0772b754075d3d1cd2c796f2564713368cd8225a33eadfcc972b83"
    DISK w95t
    SLAVE_DRIVE flop
    TIMEOUT 60
    REPLACE "|drivesm|mask=0x0000001C" "|drivesm|mask=0x0000000C"
    MASK "(\\|timem\\|ms=)[0-9]+$" "\\1*"
    LABELS win32)

# What Q72FLOP left on D:, read from the disk after the run and held to what
# Windows 95 left (w95tests/REF/OSR2/RESULTS/DISK): the root's label and KEEP,
# and every slot of KEEP, its aliases and long names, their checksums,
# attributes, sizes and the times the probe set, and "." and ".." stamped as
# KEEP itself was. Masked: which cluster each file took, and the run's own
# moments, only said to be there.
add_test(NAME w95t.q72flop_keep
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tools/fat_entries.py" compare
            "${CMAKE_CURRENT_BINARY_DIR}/logs/w95t.q72flop.slave.img@@32256"
            "${CMAKE_SOURCE_DIR}/w95tests/REF/OSR2/RESULTS/DISK/Q72FLOP.TXT")
set_tests_properties(w95t.q72flop PROPERTIES FIXTURES_SETUP w95t_q72flop_disk)
set_tests_properties(w95t.q72flop_keep PROPERTIES
    FIXTURES_REQUIRED w95t_q72flop_disk
    LABELS "w95t;historical"
    PASS_REGULAR_EXPRESSION "fat_entries: the disk matches")

forever95_add_w95t_test(C06STR
    "c9b6651da4abd59c75ba2c1f24b6246bf7dd0a3f3eb8381800a5aaf9e01cfec0")
forever95_add_w95t_test(C07HEAP
    "3e3bc98882701dd2cd1f084730936e3816b57d5b58ac44dc55d5a4d599a38bb6"
    ALSO_CPU 486)
forever95_add_w95t_test(C09FMT
    "e948b9142fcc60ab4a0dae425055c17ea32b907867791db563ba61d5d338d982")
forever95_add_w95t_test(C11CPP
    "f1bd8db5668ac25527e991fe500584c79281f38adea5e8025b09b021d5b39bfa")

# TG11's acceptance: a preserved program run three times in one boot, each run
# in an address space of its own that is destroyed after it, with every frame
# given back and everything placed where it was the first time (ADR-054). The
# DLL program moves a DLL and relocates it on every run. Each run is a new
# primary thread, with a TID of its own and its block at the same address
# (ADR-056).
set(FOREVER95_REPEAT_EXPECT
    "TEST_BEGIN: process.repeat"
    "CHECK: repeat_exited PASS"
    "CHECK: repeat_same_exit PASS"
    "CHECK: repeat_same_placement PASS"
    "CHECK: repeat_own_space PASS"
    "CHECK: repeat_frames PASS"
    "CHECK: repeat_threads PASS"
    "CHECK: repeat_distinct_pids PASS"
    "CHECK: boot_objects_intact PASS"
    "TEST_RESULT: PASS")

# A program that takes memory and gives it back. No C runtime is linked into it.
forever95_historical_binary(FOREVER95_W95T_M01VALL
    "w95tests/REF/OSR2/BIN/M01VALL.EXE"
    "b550cdb0cd77cc097029673b82746cfccfcdd46c6fce3b7d44cef32373f8c0fc")

forever95_add_qemu_test(
    NAME process.repeat.hello
    SUITE process.repeat
    ALSO_CPU 486
    APP "${FOREVER95_W95T_M01VALL}"
    LABELS "process;historical"
    EXPECT
        ${FOREVER95_REPEAT_EXPECT}
        "APP_STDOUT: W95T|M01VALL|PASS|base=0x"
        "PROCESS_RUN: cycle=1 exit=0 image=00400000"
        "PROCESS_RUN: cycle=2 exit=0 image=00400000"
        "PROCESS_RUN: cycle=3 exit=0 image=00400000"
    REJECT ${FOREVER95_W95T_REJECT})

forever95_add_qemu_test(
    NAME process.repeat.dll
    SUITE process.repeat
    APP "${FOREVER95_VC2_D13RELO}"
    LIBRARIES "${FOREVER95_VC2_D13LIBA}" "${FOREVER95_VC2_D13LIBB}"
    LABELS "process;dll;historical"
    EXPECT
        ${FOREVER95_REPEAT_EXPECT}
        "APP_STDOUT: W95T|D13RELO|PASS|base_a=0x10000000|base_b=0x00410000|moved=0x00410000|hdr_rebased=0|moved_hdr_base=0x10000000"
        "PROCESS_RUN: cycle=1 exit=0 image=00400000"
        "PROCESS_RUN: cycle=2 exit=0 image=00400000"
        "PROCESS_RUN: cycle=3 exit=0 image=00400000"
    REJECT ${FOREVER95_W95T_REJECT})

# ADR-050: nothing the kernel or a test program contains may need a CPU later
# than the 80386. QEMU cannot show it, so the disassembly is read instead. The
# preserved binaries are left out: they are not ours to change, and Visual C++
# 2.0 could not emit any of these.
# TG15: every process has an environment block of its own, which it may
# change in place, and GetEnvironmentVariableA reads it. Run three times in one
# boot, each run has to find the block as every process starts with it, which
# is what shows the change stayed in the process that made it (ADR-059).
if(FOREVER95_CAN_BUILD_PE_FIXTURES)
    forever95_build_pe_fixture(
        NAME app_env
        SOURCE app_env.c
        DEF kernel32_env.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_ENV_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_heap
        SOURCE app_heap.c
        DEF kernel32_heap.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_HEAP_FIXTURE)

    # TG27: RaiseException with no SEH dispatch, unhandled at once.
    forever95_build_pe_fixture(
        NAME app_raise
        SOURCE app_raise.c
        DEF kernel32_raise.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_RAISE_FIXTURE)

    # C1: DebugBreak with no debugger, unhandled at once as RaiseException's is.
    forever95_build_pe_fixture(
        NAME app_debugbreak
        SOURCE app_debugbreak.c
        DEF kernel32_debugbreak.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_DEBUGBREAK_FIXTURE)

    # C1: a critical section never initialized, an access violation as on
    # Windows 95.
    forever95_build_pe_fixture(
        NAME app_critsec_bad
        SOURCE app_critsec_bad.c
        DEF kernel32_critsec_bad.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_CRITSEC_BAD_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_heap_corrupt
        SOURCE app_heap_corrupt.c
        DEF kernel32_heap_corrupt.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_HEAP_CORRUPT_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_heap_overrun
        SOURCE app_heap_overrun.c
        DEF kernel32_heap_overrun.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_HEAP_OVERRUN_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_global
        SOURCE app_global.c
        DEF kernel32_global.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_GLOBAL_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.environment
        APP "${FOREVER95_APP_ENV_FIXTURE}"
        LABELS "win32;process"
        EXPECT
            "TEST_BEGIN: k32.environment"
            "CHECK: env_pristine PASS"
            "CHECK: env_found PASS"
            "CHECK: env_any_case PASS"
            "CHECK: env_too_small PASS"
            "CHECK: env_size_query PASS"
            "CHECK: env_missing PASS"
            "CHECK: env_whole_name PASS"
            "CHECK: env_bad_pointers PASS"
            "CHECK: env_freed PASS"
            "CHECK: env_in_place PASS"
            "CHECK: env_stack_balance PASS"
            "CHECK: env_set PASS"
            "CHECK: env_delete PASS"
            "CHECK: env_set_refusals PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # G1: IsBadReadPtr, IsBadWritePtr and IsBadCodePtr on Q42SYS's addresses.
    forever95_build_pe_fixture(
        NAME app_badptr
        SOURCE app_badptr.c
        DEF kernel32_badptr.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_BADPTR_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.badptr
        ALSO_CPU 486
        APP "${FOREVER95_APP_BADPTR_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.badptr"
            "CHECK: badptr_read PASS"
            "CHECK: badptr_write PASS"
            "CHECK: badptr_code PASS"
            "CHECK: badptr_stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # G1: private heaps, HeapValidate and DeleteCriticalSection, as Q42SYS and
    # Q53GAME saw Windows 95 answer.
    forever95_build_pe_fixture(
        NAME app_privheap
        SOURCE app_privheap.c
        DEF kernel32_privheap.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_PRIVHEAP_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.privheap
        ALSO_CPU 486
        APP "${FOREVER95_APP_PRIVHEAP_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.privheap"
            "CHECK: privheap_growable PASS"
            "CHECK: privheap_bounded PASS"
            "CHECK: privheap_destroy PASS"
            "CHECK: privheap_validate PASS"
            "CHECK: privheap_critsec PASS"
            "CHECK: privheap_stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # G1: what a C runtime asks before main, as Q53GAME saw Windows 95 answer.
    forever95_build_pe_fixture(
        NAME app_procsetup
        SOURCE app_procsetup.c
        DEF kernel32_procsetup.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_PROCSETUP_FIXTURE)

    # T1: a program starts itself again with CreateProcessA, as Q54PROC does,
    # waits for each child and reads what it ended with (ADR-168). A text
    # module stands for the file that is no program. Two children are left
    # behind: one outlives its parent and prints after it, one is blocked for
    # good and ends with the run; nothing of either may be left.
    forever95_build_pe_fixture(
        NAME app_spawn
        SOURCE app_spawn.c
        DEF kernel32_spawn.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_SPAWN_FIXTURE)

    forever95_add_qemu_test(
        NAME process.spawn
        ALSO_CPU 486
        APP "${FOREVER95_APP_SPAWN_FIXTURE}"
        LIBRARIES "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/REV.TXT"
        LABELS "process;win32"
        TIMEOUT 30
        EXPECT
            "TEST_BEGIN: process.spawn"
            "CHECK: spawn_ended PASS"
            "CHECK: spawn_running PASS"
            "CHECK: spawn_refused PASS"
            "CHECK: spawn_command_only PASS"
            "CHECK: spawn_faulted PASS"
            "CHECK: spawn_many PASS"
            "CHECK: spawn_command_line PASS"
            "CHECK: spawn_left_behind PASS"
            "CHECK: spawn_stack_balance PASS"
            "CHECK: spawn_startup PASS"
            "CHECK: spawn_environment PASS"
            "CHECK: spawn_directory PASS"
            "CHECK: spawn_inherit PASS"
            "CHECK: spawn_duplicate PASS"
            "CHECK: spawn_terminate PASS"
            "CHECK: spawn_suspended PASS"
            "USER_EXCEPTION: pid=6 tid="
            "PROCESS_EXIT: pid=6 reason=exception code=C0000005"
            "APP_STDOUT: spawn: outlived"
            "CHECK: processes_released PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: objects_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # The same program, /control: WinExec, which keeps no handle to its child,
    # and command lines up to the 1,023 bytes a child may be given.
    forever95_add_qemu_test(
        NAME process.spawn_control
        ALSO_CPU 486
        APP "${FOREVER95_APP_SPAWN_FIXTURE}"
        ARGS "/control"
        LIBRARIES "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/REV.TXT"
        LABELS "process;win32"
        TIMEOUT 30
        EXPECT
            "TEST_BEGIN: process.spawn_control"
            "CHECK: spawn_winexec PASS"
            "CHECK: spawn_control_stack_balance PASS"
            "CHECK: spawn_open PASS"
            "CHECK: spawn_pool PASS"
            "CHECK: spawn_slot_kept PASS"
            "CHECK: spawn_thread_handle PASS"
            "CHECK: spawn_long_line PASS"
            "APP_STDOUT: spawn: winexec child"
            "CHECK: processes_released PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: objects_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    # The runtime kernel with a child: its line comes out, the program's
    # outcome and status are its own, and the run ends once nothing is left.
    forever95_add_runtime_test(
        NAME runtime.spawn
        APP "${FOREVER95_APP_SPAWN_FIXTURE}"
        ARGS "/runtime"
        LABELS "runtime;process;win32"
        EXPECT
            "APP: entered"
            "APP_STDOUT: spawn: child ran"
            "RUN: exited"
            "APP_EXIT: 7"
            "APP_STDOUT: spawn: left behind"
            "RUN: done"
        REJECT
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    # T8: init's private calls, from a program the runtime kernel boots as
    # INIT.EXE: the log from its first line after more than the early ring
    # holds, a line of init's, a read woken by a later line, three children
    # refused each call, a child's output kept out of the log, and a child the
    # end of every other process ends (ADR-174).
    forever95_build_pe_fixture(
        NAME app_init_calls
        SOURCE app_init_calls.c
        DEF kernel32_init_calls.def
        LIBRARIES advapi32_init_calls.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_INIT_CALLS_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_init_shown
        SOURCE app_init_shown.c
        DEF kernel32_init_shown.def
        LIBRARIES user32_init_shown.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_INIT_SHOWN_FIXTURE)

    forever95_add_runtime_test(
        NAME runtime.init_calls
        APP "${FOREVER95_APP_INIT_CALLS_FIXTURE}"
        INIT
        LABELS "runtime;process;win32"
        TIMEOUT 30
        EXPECT
            "APP: entered"
            "INIT: calls: written"
            "INIT: calls: woken"
            "APP: fault syscall 0000F00F"
            "APP: fault syscall 0000F010"
            "APP: fault syscall 0000F011"
            "APP: fault syscall 0000F012"
            "APP: fault syscall 0000F013"
            "APP: fault syscall 0000F014"
            "APP: fault syscall 0000F015"
            "APP: fault syscall 0000F016"
            "APP: fault syscall 0000F017"
            "APP_STDOUT: calls: a child's output"
            "INIT: calls: after the child"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "not this"
            "INIT: calls: a child's line"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    # T8: INIT.EXE starts the shell SYSTEM.INI names, says how it ended, and
    # asks for R or S from its standard input, here STDIN.TXT. It holds one
    # R; then the input runs out, and with nobody left to ask, init shuts
    # down. The shell prints its line once for each start (ADR-174).
    forever95_add_runtime_test(
        NAME runtime.init_hello
        INIT
        SHELL "${FOREVER95_PLAIN_APP}"
        INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/restart.txt"
        STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/init/hello_twice.txt"
        LABELS "runtime;process;historical"
        EXPECT
            "INIT: starting P12LERR.EXE"
            "INIT: P12LERR.EXE ended, exit code 0"
            "INIT: press R to start P12LERR.EXE again, S to shut down"
            "INIT: shutting down"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Without a SYSTEM.INI there is no shell, and an R is no answer: only S is.
    forever95_add_runtime_test(
        NAME runtime.init_no_shell
        INIT
        INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/restart_then_shut_down.txt"
        LABELS "runtime;process"
        EXPECT
            "INIT: no shell in SYSTEM.INI's [boot] section"
            "INIT: press S to shut down"
            "INIT: there is no shell to start again"
            "INIT: shutting down"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "INIT: starting"
            "APP: fault"
            "PANIC:")

    # Init says what the shell's exit code was: P01EXIT's is 37.
    forever95_historical_binary(FOREVER95_W95T_P01EXIT_SHELL "w95tests/REF/OSR2/BIN/P01EXIT.EXE"
        "6a69af49887d5266666445a61034c503eaba0b6d632f22934bff3f4e5c53d47c")
    forever95_add_runtime_test(
        NAME runtime.init_exit_code
        INIT
        SHELL "${FOREVER95_W95T_P01EXIT_SHELL}"
        INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/shut_down.txt"
        LABELS "runtime;process;historical"
        EXPECT
            "INIT: P01EXIT.EXE ended, exit code 37"
            "INIT: shutting down"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "APP: fault"
            "PANIC:")

    # A shell the boot lacks cannot start; init says why, and still asks.
    # Its SYSTEM.INI has a comment and blanks around the key and value.
    forever95_add_runtime_test(
        NAME runtime.init_bad_shell
        INIT
        LIBRARIES "${CMAKE_CURRENT_SOURCE_DIR}/init/missing/SYSTEM.INI"
        INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/shut_down.txt"
        LABELS "runtime;process"
        EXPECT
            "INIT: starting MISSING.EXE"
            "INIT: MISSING.EXE could not start, error 2"
            "INIT: press R to start MISSING.EXE again, S to shut down"
            "INIT: shutting down"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "APP: fault"
            "PANIC:")

    # ADR-192: the registry kept on C:, one boot each. Init writes SYSTEM.REG
    # and USER.REG, what differs from the defaults, when a RegFlushKey asks;
    # it makes the registry from them at boot; and it keeps aside a file that
    # is not REGEDIT4, the defaults standing.
    forever95_build_disk(
        NAME keep
        IDE
        MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/disks/keep.txt"
        OUT_VARIABLE keep_disk)
    forever95_build_disk(
        NAME keep_loaded
        IDE
        MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/disks/keep_loaded.txt"
        FILES "${CMAKE_CURRENT_SOURCE_DIR}/disks/keep_system.reg"
              "${CMAKE_CURRENT_SOURCE_DIR}/disks/keep_user.reg"
        OUT_VARIABLE keep_loaded_disk)
    forever95_build_disk(
        NAME keep_bad
        MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/disks/keep_bad.txt"
        FILES "${CMAKE_CURRENT_SOURCE_DIR}/disks/keep_bad.reg"
        OUT_VARIABLE keep_bad_disk)
    forever95_build_disk(
        NAME keep_new
        MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/disks/keep_new.txt"
        FILES "${CMAKE_CURRENT_SOURCE_DIR}/disks/keep_system.reg"
        OUT_VARIABLE keep_new_disk)

    forever95_build_pe_fixture(
        NAME app_registry_kept
        SOURCE app_registry_kept.c
        DEF kernel32_registry_kept.def
        LIBRARIES advapi32_registry_kept.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_REGISTRY_KEPT_FIXTURE)

    forever95_add_runtime_test(
        NAME runtime.registry_saved
        INIT
        SHELL "${FOREVER95_APP_REGISTRY_KEPT_FIXTURE}"
        SHELL_ARGS "/s"
        SYSTEM c_drive
        LIBRARIES "${keep_disk}"
        INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/shut_down.txt"
        LABELS "runtime;process;component"
        TIMEOUT 30
        EXPECT
            "INIT: C: mounted"
            "INIT: the registry is kept in C:\\WINDOWS"
            "ended, exit code 0"
            "INIT: shutting down"
            "INIT: C: unmounted"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "kept for this boot only"
            "could not"
            "APP: fault"
            "PANIC:")

    forever95_add_runtime_test(
        NAME runtime.registry_loaded
        INIT
        SHELL "${FOREVER95_APP_REGISTRY_KEPT_FIXTURE}"
        SHELL_ARGS "/l"
        SYSTEM c_drive
        LIBRARIES "${keep_loaded_disk}"
        INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/shut_down.txt"
        LABELS "runtime;process;component"
        TIMEOUT 30
        EXPECT
            "INIT: the registry is kept in C:\\WINDOWS"
            "ended, exit code 0"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "kept for this boot only"
            "not REGEDIT4"
            "could not"
            "APP: fault"
            "PANIC:")

    forever95_add_runtime_test(
        NAME runtime.registry_bad
        INIT
        SHELL "${FOREVER95_APP_REGISTRY_KEPT_FIXTURE}"
        SHELL_ARGS "/b"
        SYSTEM c_drive
        LIBRARIES "${keep_bad_disk}"
        INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/shut_down.txt"
        LABELS "runtime;process;component"
        TIMEOUT 30
        EXPECT
            "INIT: C:\\WINDOWS\\SYSTEM.REG is not REGEDIT4 at line 2, kept aside as .BAD"
            "INIT: the registry is kept in C:\\WINDOWS"
            "ended, exit code 0"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "kept for this boot only"
            "could not"
            "APP: fault"
            "PANIC:")

    # A boot that ended between writing SYSTEM.NEW and putting it in place
    # of SYSTEM.REG left only the .NEW: init reads that and renames it.
    forever95_add_runtime_test(
        NAME runtime.registry_new
        INIT
        SHELL "${FOREVER95_APP_REGISTRY_KEPT_FIXTURE}"
        SHELL_ARGS "/n"
        SYSTEM c_drive
        LIBRARIES "${keep_new_disk}"
        INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/shut_down.txt"
        LABELS "runtime;process;component"
        TIMEOUT 30
        EXPECT
            "INIT: the registry is kept in C:\\WINDOWS"
            "ended, exit code 0"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "kept for this boot only"
            "not REGEDIT4"
            "could not"
            "APP: fault"
            "PANIC:")

    # Nothing is written while nothing changes: booted twice on an IDE disk
    # with SYSTEM.REG and USER.REG, the registry they made unchanged, the
    # second boot finds both files as the disk was made.
    forever95_add_runtime_test(
        NAME runtime.registry_unchanged
        INIT
        SHELL "${FOREVER95_APP_REGISTRY_KEPT_FIXTURE}"
        SHELL_ARGS "/l"
        SYSTEM c_ide
        DRIVE keep_loaded
        BOOTS 2
        INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/shut_down.txt"
        LABELS "runtime;process;component"
        TIMEOUT 30
        BOOT_EXPECT
            "1:INIT: the registry is kept in C:\\WINDOWS"
            "1:ended, exit code 0"
            "1:INIT: C: unmounted"
            "2:INIT: the registry is kept in C:\\WINDOWS"
            "2:ended, exit code 0"
            "2:INIT: C: unmounted"
        REJECT
            "kept for this boot only"
            "could not"
            "APP: fault"
            "PANIC:")

    # ADR-192, ADR-194: what a program changes outlives the boot. Booted twice
    # on one IDE disk, the shell's first boot sets values of every kind and
    # deletes defaults, writes WIN.INI with a flush and C:\PERSIST.INI without
    # one, and leaves the registry and that file to init's shut down; its
    # second boot finds all of it.
    forever95_build_pe_fixture(
        NAME app_persist
        SOURCE app_persist.c
        DEF kernel32_persist.def
        LIBRARIES advapi32_persist.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_PERSIST_FIXTURE)

    forever95_add_runtime_test(
        NAME runtime.persist
        INIT
        SHELL "${FOREVER95_APP_PERSIST_FIXTURE}"
        SYSTEM c_ide
        DRIVE keep
        BOOTS 2
        INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/shut_down.txt"
        LABELS "runtime;process;component"
        TIMEOUT 30
        BOOT_EXPECT
            "1:INIT: C: mounted"
            "1:INIT: the registry is kept in C:\\WINDOWS"
            "1:ended, exit code 10"
            "1:INIT: C: unmounted"
            "2:INIT: C: mounted"
            "2:INIT: the registry is kept in C:\\WINDOWS"
            "2:ended, exit code 0"
            "2:INIT: C: unmounted"
        EXPECT
            "COMPONENT_OUT: ata: the IDE disk: 131072 sectors"
        REJECT
            "kept for this boot only"
            "not REGEDIT4"
            "could not"
            "APP: fault"
            "PANIC:")

    # T8b (ADR-183): init mounts the drive the boot's FAT server offers before
    # it starts the shell, which reads a file from it, and unmounts it as it
    # shuts down; nothing tells the server to mount but init.
    forever95_build_pe_fixture(
        NAME app_init_drive
        SOURCE app_init_drive.c
        DEF kernel32_init_drive.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_INIT_DRIVE_FIXTURE)

    forever95_add_runtime_test(
        NAME runtime.init_mount
        INIT
        SHELL "${FOREVER95_APP_INIT_DRIVE_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_HAND}"
        INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/shut_down.txt"
        LABELS "runtime;process;component"
        EXPECT
            "COMPONENT: fat ready"
            "COMPONENT_OUT: fat: C: mounted, 8 sectors a cluster"
            "INIT: C: mounted"
            "ended, exit code 0"
            "INIT: shutting down"
            "COMPONENT_OUT: fat: C: unmounted"
            "INIT: C: unmounted"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "VOLUME: mounting"
            "could not be mounted"
            "cannot be mounted"
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # D: beside C:, both on IDE disks (ADR-195): init mounts every drive the
    # boot's servers offer, D: too, and unmounts both as it shuts down.
    forever95_add_runtime_test(
        NAME runtime.init_mount_d
        INIT
        SHELL "${FOREVER95_APP_INIT_DRIVE_FIXTURE}"
        SYSTEM c_ide_d_ide
        DRIVE hand
        SLAVE_DRIVE flop
        INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/shut_down.txt"
        LABELS "runtime;process;component"
        EXPECT
            "COMPONENT: fat ready"
            "COMPONENT: fat_d ready"
            "COMPONENT_OUT: fat: C: mounted, 1 sectors a cluster"
            "COMPONENT_OUT: fat_d: D: mounted, 1 sectors a cluster"
            "INIT: C: mounted"
            "INIT: D: mounted"
            "ended, exit code 0"
            "INIT: shutting down"
            "COMPONENT_OUT: fat: C: unmounted"
            "COMPONENT_OUT: fat_d: D: unmounted"
            "INIT: C: unmounted"
            "INIT: D: unmounted"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "VOLUME: mounting"
            "could not be mounted"
            "cannot be mounted"
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # T8b (ADR-184): init starts again a server of the boot's list that ends,
    # here a FAT server that a request naming C:\DIE ends, and mounts C: again:
    # the shell finds what it wrote and flushed there, its old handle not
    # ready, and a new open untouched by that handle's close. A server that
    # ends a fourth time is left as it is, and C: with it.
    forever95_build_pe_fixture(
        NAME app_init_remount
        SOURCE app_init_remount.c
        DEF kernel32_init_remount.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_INIT_REMOUNT_FIXTURE)

    forever95_add_runtime_test(
        NAME runtime.init_remount
        INIT
        SHELL "${FOREVER95_APP_INIT_REMOUNT_FIXTURE}"
        SYSTEM c_drive_dies
        LIBRARIES "${FOREVER95_DISK_HAND}"
        INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/shut_down.txt"
        LABELS "runtime;process;component"
        TIMEOUT 30
        EXPECT
            "INIT: C: mounted"
            "INIT: fat ended"
            "INIT: restarting fat"
            "COMPONENT: fat ready"
            "INIT: C: mounted again"
            "PROFILE: C:\\STALE.INI: its changes are lost, its drive went away"
            "app_init_remount.exe ended, exit code 0"
            "INIT: shutting down"
            "INIT: C: unmounted"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "not restarted"
            "could not start again"
            "could not be"
            "APP: fault"
            "PANIC:")

    forever95_add_runtime_test(
        NAME runtime.init_remount_limit
        INIT
        SHELL "${FOREVER95_APP_INIT_REMOUNT_FIXTURE}"
        SHELL_ARGS "/limit"
        SYSTEM c_drive_dies
        LIBRARIES "${FOREVER95_DISK_HAND}"
        INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/shut_down.txt"
        LABELS "runtime;process;component"
        TIMEOUT 40
        EXPECT
            "INIT: C: mounted again"
            "INIT: fat ended again, not restarted"
            "app_init_remount.exe ended, exit code 0"
            "INIT: shutting down"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "could not start again"
            "could not be"
            "INIT: C: unmounted"
            "APP: fault"
            "PANIC:")

    # A component of the boot's list that ends before it is ready stops the
    # list (ADR-177), and init is not told of it: it never started (ADR-184).
    forever95_add_runtime_test(
        NAME runtime.init_component_unready
        INIT
        SHELL "${FOREVER95_PLAIN_APP}"
        SYSTEM ppc
        INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/shut_down.txt"
        LABELS "runtime;process;component;historical"
        EXPECT
            "COMPONENT: raw failed ended before it was ready"
            "INIT: P12LERR.EXE ended, exit code 0"
            "INIT: shutting down"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "INIT: raw ended"
            "INIT: restarting"
            "APP: fault"
            "PANIC:")

    # A boot whose list serves C: from no disk: the mount fails, not ready,
    # and init asks, in its console where there is no window system to show
    # a dialog. R tries again, C goes on without it, and the shell finds C:
    # not ready; then S at the shell's question. S at the first question shuts
    # down before any shell starts.
    if(NOT FOREVER95_GUI)
        forever95_add_runtime_test(
            NAME runtime.init_mount_fail
            INIT
            SHELL "${FOREVER95_APP_INIT_DRIVE_FIXTURE}"
            SYSTEM c_drive
            INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/retry_go_on.txt"
            LABELS "runtime;process;component"
            EXPECT
                "COMPONENT_OUT: fat: C: cannot be mounted: FatFs says 3"
                "INIT: C: could not be mounted, error 21"
                "INIT: press R to try C: again, C to go on without it, S to shut down"
                "INIT: trying C: again"
                "INIT: going on without C:"
                "INIT: the registry is kept for this boot only"
                "ended, exit code 21"
                "INIT: shutting down"
                "APP_EXIT: 0"
                "RUN: done"
            REJECT
                "INIT: C: mounted"
                "INIT: C: unmounted"
                "APP: fault"
                "PANIC:")

        # With nothing to read there is nobody to answer: the boot goes on
        # without C:, and the shell's question ends it.
        forever95_add_runtime_test(
            NAME runtime.init_mount_unasked
            INIT
            SHELL "${FOREVER95_APP_INIT_DRIVE_FIXTURE}"
            SYSTEM c_drive
            INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/no_answer.txt"
            LABELS "runtime;process;component"
            EXPECT
                "INIT: C: could not be mounted, error 21"
                "INIT: going on without C:"
                "ended, exit code 21"
                "INIT: shutting down"
                "APP_EXIT: 0"
                "RUN: done"
            REJECT
                "INIT: trying"
                "INIT: C: mounted"
                "APP: fault"
                "PANIC:")

        forever95_add_runtime_test(
            NAME runtime.init_mount_stop
            INIT
            SHELL "${FOREVER95_APP_INIT_DRIVE_FIXTURE}"
            SYSTEM c_drive
            INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/shut_down.txt"
            LABELS "runtime;process;component"
            EXPECT
                "INIT: C: could not be mounted, error 21"
                "INIT: shutting down"
                "APP_EXIT: 0"
                "RUN: done"
            REJECT
                "INIT: starting"
                "INIT: going on without"
                "INIT: C: mounted"
                "APP: fault"
                "PANIC:")
    endif()

    forever95_add_qemu_test(
        NAME k32.procsetup
        ALSO_CPU 486
        APP "${FOREVER95_APP_PROCSETUP_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.procsetup"
            "CHECK: procsetup_pseudo PASS"
            "CHECK: procsetup_duplicate PASS"
            "CHECK: procsetup_handle_count PASS"
            "CHECK: procsetup_modes PASS"
            "CHECK: procsetup_command_line_w PASS"
            "CHECK: procsetup_debug_string PASS"
            "CHECK: procsetup_stack_balance PASS"
            "CHECK: procsetup_process_wait PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # C1: the small calls COMCTL32 and Q42SYS ask of KERNEL32, with Windows
    # 95's answers.
    forever95_build_pe_fixture(
        NAME app_sysmisc
        SOURCE app_sysmisc.c
        DEF kernel32_sysmisc.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_SYSMISC_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.sysmisc
        ALSO_CPU 486
        APP "${FOREVER95_APP_SYSMISC_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.sysmisc"
            "CHECK: sysmisc_interlocked PASS"
            "CHECK: sysmisc_move PASS"
            "CHECK: sysmisc_thread_calls PASS"
            "CHECK: sysmisc_locale PASS"
            "CHECK: sysmisc_dbcs PASS"
            "CHECK: sysmisc_string_pointer PASS"
            "CHECK: sysmisc_string_pointer_w PASS"
            "CHECK: sysmisc_file_size PASS"
            "CHECK: sysmisc_stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # C2: KERNEL32 imported by Windows 95's own ordinals, as COMCTL32 imports
    # its #36.
    forever95_build_pe_fixture(
        NAME app_k32_ordinals
        SOURCE app_k32_ordinals.c
        DEF kernel32_ordinals.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_K32_ORDINALS_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.ordinals
        ALSO_CPU 486
        APP "${FOREVER95_APP_K32_ORDINALS_FIXTURE}"
        LABELS "win32;pe"
        EXPECT
            "TEST_BEGIN: k32.ordinals"
            "CHECK: k32_ordinals_bound PASS"
            "CHECK: k32_ordinals_called PASS"
            "CHECK: k32_ordinals_stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # C2: the flat thunks' connection with no Win16 behind it (ADR-165): a DLL
    # that connects a thunk in its DllMain attaches; one whose thunk data is
    # not a thunk's does not.
    forever95_build_pe_library(
        NAME THUNKLS.DLL
        SOURCE lib_thunk_ls.c
        EXPORTS lib_thunk_ls.def
        DEF kernel32_thunk_dll.def
        ENTRY _DllMain@12
        IMAGE_BASE 0x10200000
        OUT_VARIABLE FOREVER95_THUNKLS_FIXTURE)

    forever95_build_pe_library(
        NAME THUNKBAD.DLL
        SOURCE lib_thunk_bad.c
        EXPORTS lib_thunk_bad.def
        DEF kernel32_thunk_dll.def
        ENTRY _DllMain@12
        IMAGE_BASE 0x10300000
        OUT_VARIABLE FOREVER95_THUNKBAD_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_thunks
        SOURCE app_thunks.c
        DEF kernel32_thunks.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_THUNKS_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.thunks
        ALSO_CPU 486
        APP "${FOREVER95_APP_THUNKS_FIXTURE}"
        LIBRARIES "${FOREVER95_THUNKLS_FIXTURE}" "${FOREVER95_THUNKBAD_FIXTURE}"
        LABELS "win32;dll"
        EXPECT
            "TEST_BEGIN: k32.thunks"
            "CHECK: k32_thunks_attach PASS"
            "CHECK: k32_thunks_refused PASS"
            "CHECK: k32_thunks_reasons PASS"
            "CHECK: k32_thunks_map_fix PASS"
            "CHECK: k32_thunks_stack_balance PASS"
            "CHECK: k32_thunks_stubs PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # A call into 16-bit code ends the program by name (ADR-165): through a
    # thunk's QT stub, FT_Thunk itself, and FreeLibrary16, imported as #36 as
    # COMCTL32 imports it.
    foreach(trap IN ITEMS qt ft free16)
        if(trap STREQUAL "qt")
            set(trap_name QT_Thunk)
            set(trap_libraries LIBRARIES "${FOREVER95_THUNKLS_FIXTURE}")
        elseif(trap STREQUAL "ft")
            set(trap_name FT_Thunk)
            set(trap_libraries "")
        else()
            set(trap_name FreeLibrary16)
            set(trap_libraries "")
        endif()
        forever95_build_pe_fixture(
            NAME app_trap_${trap}
            SOURCE app_trap_${trap}.c
            DEF kernel32_trap_${trap}.def
            PROFILE minimal
            OUT_VARIABLE trap_fixture)
        forever95_add_qemu_test(
            NAME k32.trap_${trap}
            SUITE k32.exitprocess
            APP "${trap_fixture}"
            ${trap_libraries}
            LABELS "win32;negative"
            EXPECT_FAILURE
            EXPECT
                "APP: entered"
                "K32_UNIMPLEMENTED: ${trap_name}"
                "CHECK: kernel_stack_restored PASS"
                "CHECK: exit_code FAIL"
            REJECT
                "TEST_RESULT: PASS"
                "APP_EXIT:")
    endforeach()

    # C2: the 16:16 pointer calls, KERNEL32's own code since their values
    # come and go in registers, answered as where no 16-bit selector exists.
    forever95_build_pe_fixture(
        NAME app_selectors
        SOURCE app_selectors.c
        DEF kernel32_selectors.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_SELECTORS_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.selectors
        ALSO_CPU 486
        APP "${FOREVER95_APP_SELECTORS_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.selectors"
            "CHECK: k32_selectors_map PASS"
            "CHECK: k32_selectors_map_in_frame PASS"
            "CHECK: k32_selectors_unmap PASS"
            "CHECK: k32_selectors_unmap_array PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # C1: events, as Q58REG saw Windows 95 make one and look at it.
    forever95_build_pe_fixture(
        NAME app_events
        SOURCE app_events.c
        DEF kernel32_events.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_EVENTS_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.events
        ALSO_CPU 486
        APP "${FOREVER95_APP_EVENTS_FIXTURE}"
        LABELS "win32;thread"
        EXPECT
            "TEST_BEGIN: k32.events"
            "CHECK: events_unnamed PASS"
            "CHECK: events_manual PASS"
            "CHECK: events_automatic PASS"
            "CHECK: events_wake PASS"
            "CHECK: events_named PASS"
            "CHECK: events_close PASS"
            "CHECK: events_stack_balance PASS"
            "CHECK: objects_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # Toolhelp's process snapshot (ADR-232), as SHOTSV5 reads it: the program
    # itself, a child it started, a snapshot frozen at its call, the entry's
    # sizes as Windows 95's Process32First takes them, the walk's end, and a
    # closed snapshot.
    forever95_build_pe_fixture(
        NAME app_k32_toolhelp
        SOURCE app_k32_toolhelp.c
        DEF kernel32_k32_toolhelp.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_K32_TOOLHELP_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.toolhelp
        ALSO_CPU 486
        APP "${FOREVER95_APP_K32_TOOLHELP_FIXTURE}"
        LABELS "win32;process"
        TIMEOUT 30
        EXPECT
            "TEST_BEGIN: k32.toolhelp"
            "CHECK: toolhelp_self PASS"
            "CHECK: toolhelp_child PASS"
            "CHECK: toolhelp_frozen PASS"
            "CHECK: toolhelp_sizes PASS"
            "CHECK: toolhelp_end PASS"
            "CHECK: toolhelp_closed PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # C1: anonymous file mappings in the shared arena, as Q42SYS saw Windows 95
    # place, count and refuse them.
    forever95_build_pe_fixture(
        NAME app_mapping
        SOURCE app_mapping.c
        DEF kernel32_mapping.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_MAPPING_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.mapping
        ALSO_CPU 486
        APP "${FOREVER95_APP_MAPPING_FIXTURE}"
        LABELS "win32;mm"
        EXPECT
            "TEST_BEGIN: k32.mapping"
            "CHECK: mapping_anonymous PASS"
            "CHECK: mapping_views PASS"
            "CHECK: mapping_refusals PASS"
            "CHECK: mapping_named PASS"
            "CHECK: mapping_close PASS"
            "CHECK: mapping_stack_balance PASS"
            "CHECK: mapping_offsets PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: objects_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # C1: one named mapping, two processes, each seeing the other's words.
    forever95_build_pe_fixture(
        NAME app_mapshare
        SOURCE app_mapshare.c
        DEF kernel32_mapshare.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_MAPSHARE_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.mapping_shared
        APP "${FOREVER95_APP_MAPSHARE_FIXTURE}"
        NEXT_APP "${FOREVER95_APP_MAPSHARE_FIXTURE}"
        LABELS "win32;mm;process"
        EXPECT
            "TEST_BEGIN: k32.mapping_shared"
            "CHECK: mapshare_two_live PASS"
            "CHECK: mapshare_ended PASS"
            "CHECK: mapshare_mapped PASS"
            "CHECK: mapshare_seen PASS"
            "CHECK: mapshare_same_place PASS"
            "CHECK: mapshare_released PASS"
            "CHECK: mapshare_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # C1: global and local atoms, as Q42SYS saw Windows 95 count and fold them.
    forever95_build_pe_fixture(
        NAME app_atoms
        SOURCE app_atoms.c
        DEF kernel32_atoms.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_ATOMS_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.atoms
        ALSO_CPU 486
        APP "${FOREVER95_APP_ATOMS_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.atoms"
            "CHECK: atoms_global PASS"
            "CHECK: atoms_integer PASS"
            "CHECK: atoms_local PASS"
            "CHECK: atoms_short_buffer PASS"
            "CHECK: atoms_stack_balance PASS"
            "CHECK: atoms_wide PASS"
            "CHECK: objects_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # C1: the registry through ADVAPI32, in every build: Q42SYS's registry
    # phase and Q58REG's defaults, refusals and multiple values.
    forever95_build_pe_fixture(
        NAME app_registry
        SOURCE app_registry.c
        DEF kernel32_registry.def
        LIBRARIES advapi32_registry.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_REGISTRY_FIXTURE)

    forever95_add_qemu_test(
        NAME advapi32.registry
        ALSO_CPU 486
        APP "${FOREVER95_APP_REGISTRY_FIXTURE}"
        LABELS "win32;dll"
        EXPECT
            "TEST_BEGIN: advapi32.registry"
            "CHECK: registry_keys PASS"
            "CHECK: registry_values PASS"
            "CHECK: registry_listing PASS"
            "CHECK: registry_refusals PASS"
            "CHECK: registry_defaults PASS"
            "CHECK: registry_multiple PASS"
            "CHECK: registry_deleted PASS"
            "CHECK: registry_stack_balance PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # G1: the system time, the zone and FILETIME counts.
    forever95_build_pe_fixture(
        NAME app_systime
        SOURCE app_systime.c
        DEF kernel32_systime.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_SYSTIME_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.systime
        ALSO_CPU 486
        APP "${FOREVER95_APP_SYSTIME_FIXTURE}"
        RTC 2026-10-31T13:05:09
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.systime"
            "CHECK: systime_zone PASS"
            "CHECK: systime_system PASS"
            "CHECK: systime_file_time PASS"
            "CHECK: systime_refused PASS"
            "CHECK: systime_dos_carried PASS"
            "CHECK: systime_stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # G1: the locale calls a C runtime makes, as Q53GAME saw Windows 95 answer.
    forever95_build_pe_fixture(
        NAME app_nlsmore
        SOURCE app_nlsmore.c
        DEF kernel32_nlsmore.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_NLSMORE_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.nlsmore
        ALSO_CPU 486
        APP "${FOREVER95_APP_NLSMORE_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.nlsmore"
            "CHECK: nlsmore_types PASS"
            "CHECK: nlsmore_map PASS"
            "CHECK: nlsmore_valid PASS"
            "CHECK: nlsmore_stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # The KERNEL32 calls WordPad, RICHED32 and Windows 95's OLEDLG ask: the
    # version as Windows 95 gives it, the format lists in its order, and
    # GetNumberFormatA.
    forever95_build_pe_fixture(
        NAME app_k32_wordpad
        SOURCE app_k32_wordpad.c
        DEF kernel32_k32_wordpad.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_K32_WORDPAD_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.wordpad
        ALSO_CPU 486
        APP "${FOREVER95_APP_K32_WORDPAD_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.wordpad"
            "CHECK: k32_wordpad_version PASS"
            "CHECK: k32_wordpad_dates PASS"
            "CHECK: k32_wordpad_times PASS"
            "CHECK: k32_wordpad_numbers PASS"
            "CHECK: k32_wordpad_stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # G1: files, directories, consoles, pipes and processes on an empty C:.
    forever95_build_pe_fixture(
        NAME app_files2
        SOURCE app_files2.c
        DEF kernel32_files2.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_FILES2_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.files2
        ALSO_CPU 486
        APP "${FOREVER95_APP_FILES2_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.files2"
            "CHECK: files2_paths PASS"
            "CHECK: files2_disk PASS"
            "CHECK: files2_console PASS"
            "CHECK: files2_processes PASS"
            "CHECK: files2_console_w PASS"
            "CHECK: files2_stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # T7: a console program's console, reached through CONIN$ and CONOUT$.
    forever95_build_pe_fixture(
        NAME app_console
        SOURCE app_console.c
        DEF kernel32_console.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_CONSOLE_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.console
        ALSO_CPU 486
        APP "${FOREVER95_APP_CONSOLE_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.console"
            "CHECK: console_open PASS"
            "CHECK: console_modes PASS"
            "CHECK: console_write PASS"
            "CHECK: console_close PASS"
            "CHECK: console_info PASS"
            "CHECK: console_title PASS"
            "CHECK: console_text PASS"
            "CHECK: console_fill PASS"
            "CHECK: console_scroll PASS"
            "CHECK: console_cells PASS"
            "CHECK: console_buffers PASS"
            "CHECK: console_con_names PASS"
            "CHECK: console_stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "CHECK: objects_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "APP_STDOUT:"
            "FAIL_REASON:"
            "PANIC:")

    # T7: a console's input, its records, waits and reads.
    forever95_build_pe_fixture(
        NAME app_console_input
        SOURCE app_console_input.c
        DEF kernel32_console_input.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_CONSOLE_INPUT_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.console_input
        ALSO_CPU 486
        APP "${FOREVER95_APP_CONSOLE_INPUT_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.console_input"
            "CHECK: console_input_records PASS"
            "CHECK: console_input_wait PASS"
            "CHECK: console_input_cooked PASS"
            "CHECK: console_input_raw PASS"
            "CHECK: console_input_end PASS"
            "CHECK: console_input_constants PASS"
            "CHECK: console_input_stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "CHECK: objects_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "APP_STDOUT:"
            "FAIL_REASON:"
            "PANIC:")

    # T7: consoles left and made, and the consoles children get.
    forever95_build_pe_fixture(
        NAME app_console_life
        SOURCE app_console_life.c
        DEF kernel32_console_life.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_CONSOLE_LIFE_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.console_life
        ALSO_CPU 486
        APP "${FOREVER95_APP_CONSOLE_LIFE_FIXTURE}"
        LABELS "win32;process"
        EXPECT
            "TEST_BEGIN: k32.console_life"
            "CHECK: console_life_alloc_refused PASS"
            "CHECK: console_life_free PASS"
            "CHECK: console_life_alloc PASS"
            "CHECK: console_life_children PASS"
            "CHECK: console_life_inherit PASS"
            "CHECK: console_life_handlers PASS"
            "CHECK: console_life_stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "CHECK: objects_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "APP_STDOUT:"
            "FAIL_REASON:"
            "PANIC:")

    # ADR-272: how a process got its console, which a DOS host asks with
    # 0xF02C: its own, a parent's, or none, and whether it has a window.
    forever95_build_pe_fixture(
        NAME app_console_origin
        SOURCE app_console_origin.c
        DEF kernel32_console_origin.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_CONSOLE_ORIGIN_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.console_origin
        ALSO_CPU 486
        APP "${FOREVER95_APP_CONSOLE_ORIGIN_FIXTURE}"
        LABELS "win32;process"
        EXPECT
            "TEST_BEGIN: k32.console_origin"
            "CHECK: origin_start PASS"
            "CHECK: origin_shared PASS"
            "CHECK: origin_own PASS"
            "CHECK: origin_detached PASS"
            "CHECK: origin_freed PASS"
            "CHECK: origin_allocated PASS"
            "CHECK: origin_stack_balance PASS"
            "CHECK: objects_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "APP_STDOUT:"
            "FAIL_REASON:"
            "PANIC:")

    # T7: control events, heard by a console's processes.
    forever95_build_pe_fixture(
        NAME app_console_ctrl
        SOURCE app_console_ctrl.c
        DEF kernel32_console_ctrl.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_CONSOLE_CTRL_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.console_ctrl
        ALSO_CPU 486
        APP "${FOREVER95_APP_CONSOLE_CTRL_FIXTURE}"
        LABELS "win32;process"
        EXPECT
            "TEST_BEGIN: k32.console_ctrl"
            "CHECK: console_ctrl_handler PASS"
            "CHECK: console_ctrl_order PASS"
            "CHECK: console_ctrl_default PASS"
            "CHECK: console_ctrl_ignored PASS"
            "CHECK: console_ctrl_bad PASS"
            "CHECK: console_ctrl_stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "CHECK: objects_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "APP_STDOUT:"
            "FAIL_REASON:"
            "PANIC:")

    # T7: a console program on a console it shows, what it writes mirrored to the serial line.
    forever95_build_pe_fixture(
        NAME app_console_shown
        SOURCE app_console_shown.c
        DEF kernel32_console_shown.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_CONSOLE_SHOWN_FIXTURE)

    forever95_add_qemu_test(
        NAME console.shown
        ALSO_CPU 486
        APP "${FOREVER95_APP_CONSOLE_SHOWN_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: console.shown"
            "APP_STDOUT: SHOWN LINE"
            "APP_STDOUT: ERR"
            "APP_STDOUT: HALF"
            "CHECK: shown_outputs PASS"
            "CHECK: shown_input_console PASS"
            "CHECK: shown_title PASS"
            "CHECK: shown_half PASS"
            "CHECK: shown_stack_balance PASS"
            "CHECK: objects_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    set(FOREVER95_INPUT_PIPED "${CMAKE_BINARY_DIR}/tests/input/piped.txt")
    file(WRITE "${FOREVER95_INPUT_PIPED}" "piped")

    forever95_add_qemu_test(
        NAME console.shown_input
        APP "${FOREVER95_APP_CONSOLE_SHOWN_FIXTURE}"
        INPUT "${FOREVER95_INPUT_PIPED}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: console.shown_input"
            "APP_STDOUT: SHOWN LINE"
            "APP_STDOUT: HALF"
            "CHECK: shown_outputs PASS"
            "CHECK: shown_input_file PASS"
            "CHECK: shown_title PASS"
            "CHECK: shown_half PASS"
            "CHECK: objects_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # G1: private profiles, as Q53GAME saw Windows 95 keep one.
    forever95_build_pe_fixture(
        NAME app_privprofile
        SOURCE app_privprofile.c
        DEF kernel32_privprofile.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_PRIVPROFILE_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.privprofile
        ALSO_CPU 486
        APP "${FOREVER95_APP_PRIVPROFILE_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.privprofile"
            "CHECK: privprofile_defaults PASS"
            "CHECK: privprofile_strings PASS"
            "CHECK: privprofile_lists PASS"
            "CHECK: privprofile_numbers PASS"
            "CHECK: privprofile_files PASS"
            "CHECK: privprofile_stack_balance PASS"
            "CHECK: privprofile_windows PASS"
            "CHECK: privprofile_system PASS"
            "CHECK: privprofile_section PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # G1: resources read as data, as Q53GAME saw Windows 95 hand them out.
    forever95_build_pe_fixture(
        NAME app_resdata
        SOURCE app_resdata.c
        DEF kernel32_resdata.def
        RESOURCES app_resdata.rc
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_RESDATA_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.resdata
        ALSO_CPU 486
        APP "${FOREVER95_APP_RESDATA_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.resdata"
            "CHECK: resdata_found PASS"
            "CHECK: resdata_missing PASS"
            "CHECK: resdata_nulls PASS"
            "CHECK: resdata_stack_balance PASS"
            "CHECK: resdata_languages PASS"
            "CHECK: resdata_ex_languages PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # acrobat-setup: MoveFileExA as Windows 95 answers it, every documented
    # flag refused before any file is looked at.
    forever95_build_pe_fixture(
        NAME app_movefileex
        SOURCE app_movefileex.c
        DEF kernel32_movefileex.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_MOVEFILEEX_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.movefileex
        ALSO_CPU 486
        APP "${FOREVER95_APP_MOVEFILEEX_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.movefileex"
            "CHECK: movefileex_flags PASS"
            "CHECK: movefileex_nulls PASS"
            "CHECK: movefileex_unreadable PASS"
            "CHECK: movefileex_stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # FormatMessageA in REGEDIT's form and Q80SHL's: a string's escapes and
    # inserts, the system's texts, the program's own message table and its
    # buffer; and GetComputerNameA with room and without (80:476-491).
    forever95_build_pe_fixture(
        NAME app_k32_format_message
        SOURCE app_k32_format_message.c
        DEF kernel32_k32_format_message.def
        RESOURCES app_k32_format_message.rc
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_FORMAT_MESSAGE_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.format_message
        ALSO_CPU 486
        APP "${FOREVER95_APP_FORMAT_MESSAGE_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.format_message"
            "CHECK: format_string PASS"
            "CHECK: format_system PASS"
            "CHECK: format_module PASS"
            "CHECK: format_buffer PASS"
            "CHECK: format_computer PASS"
            "CHECK: format_stack_balance PASS"
            "CHECK: space_destroyed PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # G1: MulDiv, rounding and refusing as Q42SYS saw Windows 95 do.
    forever95_build_pe_fixture(
        NAME app_muldiv
        SOURCE app_muldiv.c
        DEF kernel32_muldiv.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_MULDIV_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.muldiv
        ALSO_CPU 486
        APP "${FOREVER95_APP_MULDIV_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.muldiv"
            "CHECK: muldiv_rounded PASS"
            "CHECK: muldiv_refused PASS"
            "CHECK: muldiv_last_error PASS"
            "CHECK: muldiv_stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # G1: the names Windows 95 exports only as failing stubs, answering as they
    # do there; NT 4.0's C runtime imports them.
    forever95_build_pe_fixture(
        NAME app_w95stubs
        SOURCE app_w95stubs.c
        DEF kernel32_w95stubs.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_W95STUBS_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.w95stubs
        ALSO_CPU 486
        APP "${FOREVER95_APP_W95STUBS_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.w95stubs"
            "CHECK: w95stubs_answers PASS"
            "CHECK: w95stubs_errors PASS"
            "CHECK: w95stubs_stack_balance PASS"
            "CHECK: w95stubs_invalid PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # acrobat-setup: ADVAPI32's security calls, which Windows 95 exports only
    # as failing stubs; Acrobat Reader 3.01's installer and uninstaller import
    # them.
    forever95_build_pe_fixture(
        NAME app_advapi32_w95stubs
        SOURCE app_advapi32_w95stubs.c
        DEF kernel32_advapi32_w95stubs.def
        LIBRARIES advapi32_w95stubs.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_ADVAPI32_W95STUBS_FIXTURE)

    forever95_add_qemu_test(
        NAME advapi32.w95stubs
        ALSO_CPU 486
        APP "${FOREVER95_APP_ADVAPI32_W95STUBS_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: advapi32.w95stubs"
            "CHECK: advstubs_answers PASS"
            "CHECK: advstubs_true_pair PASS"
            "CHECK: advstubs_errors PASS"
            "CHECK: advstubs_unwritten PASS"
            "CHECK: advstubs_stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    # TG27: the lstr calls, which answer as for no string when handed a bad
    # one, as Windows 95's do, rather than fault.
    forever95_build_pe_fixture(
        NAME app_lstr
        SOURCE app_lstr.c
        DEF kernel32_lstr.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_LSTR_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.lstr
        ALSO_CPU 486
        APP "${FOREVER95_APP_LSTR_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.lstr"
            "CHECK: lstr_length PASS"
            "CHECK: lstr_copy PASS"
            "CHECK: lstr_join PASS"
            "CHECK: lstr_compare PASS"
            "CHECK: lstr_last_error PASS"
            "CHECK: lstr_stack_balance PASS"
            "CHECK: lstr_word_sort PASS"
            "CHECK: lstr_copy_limited PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # GetLocalTime against a clock the harness starts at a known moment.
    forever95_build_pe_fixture(
        NAME app_localtime
        SOURCE app_localtime.c
        DEF kernel32_localtime.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_LOCALTIME_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.localtime
        ALSO_CPU 486
        APP "${FOREVER95_APP_LOCALTIME_FIXTURE}"
        RTC 2026-10-31T13:05:09
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.localtime"
            "CHECK: localtime_date PASS"
            "CHECK: localtime_weekday PASS"
            "CHECK: localtime_time PASS"
            "CHECK: localtime_milliseconds PASS"
            "CHECK: localtime_steady PASS"
            "CHECK: localtime_exact_size PASS"
            "CHECK: localtime_last_error PASS"
            "CHECK: localtime_stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # The locale calls, as Notepad's Time/Date and Q25NLS call them.
    forever95_build_pe_fixture(
        NAME app_locale
        SOURCE app_locale.c
        DEF kernel32_locale.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_LOCALE_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.locale
        ALSO_CPU 486
        APP "${FOREVER95_APP_LOCALE_FIXTURE}"
        RTC 2026-10-31T13:05:09
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.locale"
            "CHECK: locale_info PASS"
            "CHECK: locale_info_sizes PASS"
            "CHECK: locale_info_refusals PASS"
            "CHECK: locale_dates PASS"
            "CHECK: locale_date_refusals PASS"
            "CHECK: locale_times PASS"
            "CHECK: locale_time_now PASS"
            "CHECK: locale_last_error PASS"
            "CHECK: locale_stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # No file system: opening is not found, creating is refused, and the
    # 16-bit names still reach the standard handles.
    forever95_build_pe_fixture(
        NAME app_files
        SOURCE app_files.c
        DEF kernel32_files.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_FILES_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.files
        ALSO_CPU 486
        APP "${FOREVER95_APP_FILES_FIXTURE}"
        LABELS "win32"
        EXPECT
            "TEST_BEGIN: k32.files"
            "APP_STDOUT: FILES-LWRITE"
            "CHECK: files_open PASS"
            "CHECK: files_create PASS"
            "CHECK: files_names PASS"
            "CHECK: files_handles PASS"
            "CHECK: files_stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # The call cannot report failure, so a block in the kernel's half is a fault.
    forever95_build_pe_fixture(
        NAME app_localtime_bad
        SOURCE app_localtime.c
        DEF kernel32_localtime.def
        PROFILE minimal
        DEFINES BAD_BLOCK=1
        OUT_VARIABLE FOREVER95_APP_LOCALTIME_BAD_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.localtime_bad_block
        SUITE k32.localtime
        APP "${FOREVER95_APP_LOCALTIME_BAD_FIXTURE}"
        LABELS "win32;negative"
        EXPECT_FAILURE
        EXPECT
            "APP: entered"
            "APP: fault GetLocalTime"
            "CHECK: localtime_date FAIL"
        REJECT
            "TEST_RESULT: PASS"
            "APP_EXIT:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # TG27: the process heap, held to what Windows 95 answered Q17HEAP and
    # Q17BAD (ADR-099), with two threads allocating at once.
    forever95_add_qemu_test(
        NAME k32.heap
        ALSO_CPU 486
        APP "${FOREVER95_APP_HEAP_FIXTURE}"
        LABELS "win32;mm"
        EXPECT
            "TEST_BEGIN: k32.heap"
            "CHECK: heap_handle PASS"
            "CHECK: heap_sizes PASS"
            "CHECK: heap_reuse PASS"
            "CHECK: heap_zero PASS"
            "CHECK: heap_realloc PASS"
            "CHECK: heap_big PASS"
            "CHECK: heap_refusals PASS"
            "CHECK: heap_header PASS"
            "CHECK: heap_threads PASS"
            "CHECK: stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "CHECK: space_destroyed PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # TG27: Global and Local memory, one allocator apart from the process
    # heap, held to Q17HEAP and Q17BAD (ADR-100).
    forever95_add_qemu_test(
        NAME k32.global
        ALSO_CPU 486
        APP "${FOREVER95_APP_GLOBAL_FIXTURE}"
        LABELS "win32;mm"
        EXPECT
            "TEST_BEGIN: k32.global"
            "CHECK: global_fixed PASS"
            "CHECK: global_moveable PASS"
            "CHECK: global_realloc PASS"
            "CHECK: global_discarded PASS"
            "CHECK: global_refusals PASS"
            "CHECK: global_local PASS"
            "CHECK: global_compact PASS"
            "CHECK: global_grown PASS"
            "CHECK: stack_balance PASS"
            "CHECK: via_syscall_gate PASS"
            "CHECK: space_destroyed PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # A heap written over ends its process with 0xFFFFFFFF, as Windows 95
    # ended Q17BAD's case 12; the program's own exit would be 1.
    forever95_add_runtime_test(
        NAME runtime.heap_corrupt
        APP "${FOREVER95_APP_HEAP_CORRUPT_FIXTURE}"
        LABELS "runtime;win32;mm"
        EXPECT
            "APP: entered"
            "RUN: exited"
            "APP_EXIT: 4294967295"
            "RUN: done"
        REJECT
            "PANIC:"
            "CPU_EXCEPTION:")

    # The same case as Q17BAD makes it, on a fresh heap's only block: what it
    # overruns is the header of the heap's unused space after it.
    forever95_add_runtime_test(
        NAME runtime.heap_overrun
        APP "${FOREVER95_APP_HEAP_OVERRUN_FIXTURE}"
        LABELS "runtime;win32;mm"
        EXPECT
            "APP: entered"
            "RUN: exited"
            "APP_EXIT: 4294967295"
            "RUN: done"
        REJECT
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_add_qemu_test(
        NAME process.repeat.environment
        SUITE process.repeat
        APP "${FOREVER95_APP_ENV_FIXTURE}"
        LABELS "process;win32"
        EXPECT
            ${FOREVER95_REPEAT_EXPECT}
            "APP_EXIT: 4183441407"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")
endif()

set(FOREVER95_AUDIT_ARGUMENTS
    "${CMAKE_SOURCE_DIR}/tools/audit_i386.py"
    --objdump "${CMAKE_OBJDUMP}" --elf $<TARGET_FILE:kernel.elf> $<TARGET_FILE:forever95.elf>)
# TG14: programs run in ring 3. The purpose-built program reports its own
# selectors, flags and thread block, which only it can see (ADR-058).
if(FOREVER95_CAN_BUILD_PE_FIXTURES)
    forever95_build_pe_fixture(
        NAME app_ring3
        SOURCE app_ring3.c
        DEF kernel32_ring3.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_RING3_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.ring3
        ALSO_CPU 486
        APP "${FOREVER95_APP_RING3_FIXTURE}"
        LABELS "win32;process"
        EXPECT
            "TEST_BEGIN: k32.ring3"
            "APP: entered"
            "CHECK: ring3_code PASS"
            "CHECK: ring3_stack PASS"
            "CHECK: ring3_data PASS"
            "CHECK: ring3_flags PASS"
            "CHECK: ring3_seh_head PASS"
            "CHECK: ring3_stack_bounds PASS"
            "CHECK: ring3_last_error PASS"
            "CHECK: ring3_kernel32_readable PASS"
            "CHECK: entered_via_trap_frame PASS"
            "CHECK: syscall_on_kernel_stack PASS"
            "CHECK: ran_at_cpl3 PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # Everything ring 3 may not do, one program each: it faults, only it ends,
    # and the real Visual C++ 2.0 hello then runs in the same boot, through
    # its whole CRT, after every frame of the first has come back.
    set(ring3_faults
        "null_read|1|vector=0E|error=00000004 cr2=00000000|C0000005"
        "rdata_write|2|vector=0E|error=00000007|C0000005"
        "thunk_write|3|vector=0E|error=00000007 cr2=BFF70000|C0000005"
        "kernel_read|4|vector=0E|error=00000005 cr2=00100000|C0000005"
        "physmap_read|5|vector=0E|error=00000005 cr2=C0000000|C0000005"
        "kernel_stack_read|6|vector=0E|error=00000005 cr2=E0001000|C0000005"
        "cli|7|vector=0D|error=00000000|C0000096"
        "out|8|vector=0D|error=00000000|C0000096"
        "breakpoint|9|vector=0D|error=0000001A|80000003")

    foreach(entry IN LISTS ring3_faults)
        string(REPLACE "|" ";" fields "${entry}")
        list(GET fields 0 fault_name)
        list(GET fields 1 fault_number)
        list(GET fields 2 fault_vector)
        list(GET fields 3 fault_detail)
        list(GET fields 4 fault_code)

        forever95_build_pe_fixture(
            NAME app_ring3_${fault_name}
            SOURCE app_ring3_fault.c
            DEF kernel32_exit.def
            PROFILE minimal
            DEFINES FAULT=${fault_number}
            OUT_VARIABLE fault_fixture)
        if(fault_name STREQUAL "null_read")
            set(FOREVER95_APP_RING3_NULL_FIXTURE "${fault_fixture}")
        endif()

        forever95_add_qemu_test(
            NAME process.ring3_${fault_name}
            SUITE process.fault_then_run
            APP "${fault_fixture}"
            NEXT_APP "${FOREVER95_PLAIN_APP}"
            LABELS "process;mm"
            EXPECT
                "APP: entered"
                "USER_EXCEPTION: pid=1 tid="
                " ${fault_vector} eip="
                " ${fault_detail}"
                "PROCESS_EXIT: pid=1 reason=exception code=${fault_code}"
                "CHECK: first_faulted PASS"
                "CHECK: fault_reclaimed PASS"
                "APP_STDOUT: W95T|P12LERR|PASS"
                "APP_EXIT: 0"
                "CHECK: next_new_pid PASS"
                "CHECK: good_after_fault PASS"
                "CHECK: space_destroyed PASS"
                "TEST_RESULT: PASS"
            REJECT
                "CPU_EXCEPTION:"
                "PANIC:"
                "FAIL_REASON:")
    endforeach()

    # TG15's acceptance (spec section 18.5): A, B and A again in one boot, each
    # a new process with its own PID and directory, reaped before the next,
    # with every frame back after each. B is the real explicit-DLL program, so
    # the module registry has to start empty in each process for A's second
    # run to be placed like its first. The second test makes A a program that
    # faults, so creation carries on after a fault, twice (ADR-059).
    set(FOREVER95_SEQUENCE_EXPECT
        "TEST_BEGIN: process.sequence"
        "CHECK: spawn_missing_refused PASS"
        "CHECK: sequence_ended PASS"
        "CHECK: sequence_distinct_pids PASS"
        "CHECK: sequence_private_root PASS"
        "CHECK: sequence_frames PASS"
        "CHECK: sequence_same_again PASS"
        "CHECK: boot_objects_intact PASS"
        "TEST_RESULT: PASS")

    forever95_add_qemu_test(
        NAME process.sequence.hello
        SUITE process.sequence
        APP "${FOREVER95_PLAIN_APP}"
        NEXT_APP "${FOREVER95_VC2_D02LOAD}"
        LIBRARIES "${FOREVER95_VC2_D02LIB}"
        LABELS "process;historical;dll"
        EXPECT
            ${FOREVER95_SEQUENCE_EXPECT}
            "APP_STDOUT: W95T|P12LERR|PASS"
            "APP_STDOUT: W95T|D02LOAD|PASS|handle=0x10000000"
            "PROCESS_RUN: pid=1 name=APP.EXE exit=00000000 image=00400000"
            "PROCESS_RUN: pid=2 name=NEXT.EXE exit=00000000 image=00400000"
            "PROCESS_RUN: pid=3 name=APP.EXE exit=00000000 image=00400000"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    forever95_add_qemu_test(
        NAME process.sequence.fault
        SUITE process.sequence
        APP "${FOREVER95_APP_RING3_NULL_FIXTURE}"
        NEXT_APP "${FOREVER95_PLAIN_APP}"
        LABELS "process;mm"
        EXPECT
            ${FOREVER95_SEQUENCE_EXPECT}
            "USER_EXCEPTION: pid=1 tid="
            "PROCESS_EXIT: pid=1 reason=exception code=C0000005"
            "USER_EXCEPTION: pid=3 tid="
            "PROCESS_EXIT: pid=3 reason=exception code=C0000005"
            "APP_STDOUT: W95T|P12LERR|PASS"
            "PROCESS_RUN: pid=2 name=NEXT.EXE exit=00000000 image=00400000"
            "PROCESS_RUN: pid=3 name=APP.EXE exit=FFFFFFFF"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # TG15's isolation test (spec sections 9.6 and 18.6): two processes alive
    # at once, each with a page at 0x01000000 and the same DLL at its preferred
    # base, parked and resumed in turn by the controller. Each sees only its
    # own sentinel, count and DLL data, and gets its registers back (ADR-059).
    forever95_build_pe_library(
        NAME LIBINST.DLL
        SOURCE lib_instance.c
        EXPORTS lib_instance.def
        OUT_VARIABLE FOREVER95_LIBINST_FIXTURE)

    foreach(isolation_side "a|0x11111111" "b|0x22222222")
        string(REPLACE "|" ";" isolation_fields "${isolation_side}")
        list(GET isolation_fields 0 isolation_name)
        list(GET isolation_fields 1 isolation_sentinel)

        forever95_build_pe_fixture(
            NAME app_isolation_${isolation_name}
            SOURCE app_isolation.c
            DEF kernel32_isolation.def
            LIBRARIES lib_instance.def
            PROFILE minimal
            DEFINES SENTINEL=${isolation_sentinel}UL
            OUT_VARIABLE isolation_fixture)
        set(FOREVER95_APP_ISOLATION_${isolation_name}_FIXTURE "${isolation_fixture}")
    endforeach()

    forever95_add_qemu_test(
        NAME process.isolation
        APP "${FOREVER95_APP_ISOLATION_a_FIXTURE}"
        NEXT_APP "${FOREVER95_APP_ISOLATION_b_FIXTURE}"
        LIBRARIES "${FOREVER95_LIBINST_FIXTURE}"
        LABELS "process;mm;dll"
        EXPECT
            "TEST_BEGIN: process.isolation"
            "CHECK: ownership_spawned PASS"
            "CHECK: ownership_beside_parked PASS"
            "CHECK: isolation_two_live PASS"
            "CHECK: isolation_same_va PASS"
            "CHECK: isolation_resumed PASS"
            "CHECK: isolation_allocated PASS"
            "CHECK: isolation_sentinel PASS"
            "CHECK: isolation_count PASS"
            "CHECK: isolation_registers PASS"
            "CHECK: isolation_dll_instance PASS"
            "CHECK: isolation_frames PASS"
            "DEBUG: isolation parks=8"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    # A program may park itself only when a controller that resumes it said so.
    forever95_add_qemu_test(
        NAME k32.yield_unarmed
        SUITE k32.exitprocess
        APP "${FOREVER95_APP_ISOLATION_a_FIXTURE}"
        LIBRARIES "${FOREVER95_LIBINST_FIXTURE}"
        LABELS "win32;process;negative"
        EXPECT_FAILURE
        EXPECT
            "APP: entered"
            "APP: fault syscall 0000F004"
            "CHECK: exit_code FAIL"
        REJECT
            "TEST_RESULT: PASS"
            "PANIC:"
            "CPU_EXCEPTION:")

    # The pool's sixteen processes, alive at once and never run, and a
    # seventeenth refused without taking anything.
    # TG16's cooperative scheduler (spec section 11.5): the controller starts
    # a second thread at the program's exported worker, queues both, and
    # leaves every switch after that to the threads' own yields (ADR-060).
    # Two builds, told apart by the sentinel each keeps at the same address.
    foreach(sched_side "a|0x11111111" "b|0x22222222")
        string(REPLACE "|" ";" sched_fields "${sched_side}")
        list(GET sched_fields 0 sched_name)
        list(GET sched_fields 1 sched_sentinel)

        forever95_build_pe_fixture(
            NAME app_sched_${sched_name}
            SOURCE app_sched.c
            DEF kernel32_sched.def
            EXPORTS app_sched_exports.def
            PROFILE minimal
            DEFINES SENTINEL=${sched_sentinel}UL
            OUT_VARIABLE sched_fixture)
        set(FOREVER95_APP_SCHED_${sched_name}_FIXTURE "${sched_fixture}")
    endforeach()

    foreach(sched_variant "exit_early|EXIT_EARLY" "worker_faults|WORKER_FAULTS")
        string(REPLACE "|" ";" sched_fields "${sched_variant}")
        list(GET sched_fields 0 sched_name)
        list(GET sched_fields 1 sched_define)

        forever95_build_pe_fixture(
            NAME app_sched_${sched_name}
            SOURCE app_sched.c
            DEF kernel32_sched.def
            EXPORTS app_sched_exports.def
            PROFILE minimal
            DEFINES SENTINEL=0x11111111UL ${sched_define}
            OUT_VARIABLE sched_fixture)
        set(FOREVER95_APP_SCHED_${sched_name}_FIXTURE "${sched_fixture}")
    endforeach()

    forever95_add_qemu_test(
        NAME sched.threads
        APP "${FOREVER95_APP_SCHED_a_FIXTURE}"
        LABELS "sched;thread;process"
        EXPECT
            "TEST_BEGIN: sched.threads"
            "CHECK: sched_exited PASS"
            "CHECK: sched_round_robin PASS"
            "CHECK: sched_same_space PASS"
            "CHECK: sched_in_gate PASS"
            "CHECK: syscall_on_kernel_stack PASS"
            "CHECK: sched_worker_exit PASS"
            "CHECK: sched_shared PASS"
            "CHECK: sched_registers PASS"
            "CHECK: sched_stack PASS"
            "CHECK: sched_block PASS"
            "CHECK: sched_last_error PASS"
            "CHECK: sched_argument PASS"
            "CHECK: sched_own_blocks PASS"
            "CHECK: sched_sentinel PASS"
            "CHECK: sched_threads_destroyed PASS"
            "CHECK: sched_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    # Both processes' threads in one queue: the scheduler switches inside a
    # process without touching CR3 and between them by loading the other
    # directory, and each process sees only its own page at the same address.
    forever95_add_qemu_test(
        NAME sched.processes
        ALSO_CPU 486
        APP "${FOREVER95_APP_SCHED_a_FIXTURE}"
        NEXT_APP "${FOREVER95_APP_SCHED_b_FIXTURE}"
        LABELS "sched;thread;process;mm"
        EXPECT
            "TEST_BEGIN: sched.processes"
            "CHECK: sched_exited PASS"
            "CHECK: sched_round_robin PASS"
            "CHECK: sched_cr3_switches PASS"
            "CHECK: sched_same_va PASS"
            "CHECK: sched_shared PASS"
            "CHECK: sched_registers PASS"
            "CHECK: sched_stack PASS"
            "CHECK: sched_block PASS"
            "CHECK: sched_last_error PASS"
            "CHECK: sched_argument PASS"
            "CHECK: sched_own_blocks PASS"
            "CHECK: sched_sentinel PASS"
            "CHECK: sched_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:"
            "CHECK: sched_sentinel FAIL"
            "CHECK: sched_registers FAIL")

    # A process ends with one of its threads still waiting for the CPU: the
    # primary thread calls ExitProcess, or the worker faults. The waiting
    # thread never runs again and is reaped with the process.
    forever95_add_qemu_test(
        NAME sched.exit_with_worker
        APP "${FOREVER95_APP_SCHED_exit_early_FIXTURE}"
        LABELS "sched;thread;process"
        EXPECT
            "TEST_BEGIN: sched.exit_with_worker"
            "CHECK: sched_exited PASS"
            "CHECK: sched_primary_bits PASS"
            "CHECK: sched_sibling_stopped PASS"
            "CHECK: sched_threads_destroyed PASS"
            "CHECK: sched_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    forever95_add_qemu_test(
        NAME sched.thread_fault
        APP "${FOREVER95_APP_SCHED_worker_faults_FIXTURE}"
        LABELS "sched;thread;process"
        EXPECT
            "TEST_BEGIN: sched.thread_fault"
            "USER_EXCEPTION: pid=1 tid=2 vector=0E"
            "PROCESS_EXIT: pid=1 reason=exception code=C0000005"
            "CHECK: sched_faulted PASS"
            "CHECK: sched_sibling_stopped PASS"
            "CHECK: sched_threads_destroyed PASS"
            "CHECK: sched_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # A fault in one process while another's threads wait: only the faulting
    # process ends, and the other finishes every turn.
    forever95_add_qemu_test(
        NAME sched.fault_other_runs
        APP "${FOREVER95_APP_SCHED_a_FIXTURE}"
        NEXT_APP "${FOREVER95_APP_RING3_NULL_FIXTURE}"
        LABELS "sched;thread;process"
        EXPECT
            "TEST_BEGIN: sched.fault_other_runs"
            "USER_EXCEPTION: pid=2 tid=3 vector=0E"
            "PROCESS_EXIT: pid=2 reason=exception code=C0000005"
            "CHECK: sched_fault_contained PASS"
            "CHECK: sched_exited PASS"
            "CHECK: sched_round_robin PASS"
            "CHECK: sched_shared PASS"
            "CHECK: sched_registers PASS"
            "CHECK: sched_stack PASS"
            "CHECK: sched_block PASS"
            "CHECK: sched_last_error PASS"
            "CHECK: sched_argument PASS"
            "CHECK: sched_own_blocks PASS"
            "CHECK: sched_sentinel PASS"
            "CHECK: sched_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # TG17's x87 isolation (i386-cpu-contract section 6.3, ADR-061): the
    # scheduler program's two threads, each with its own control word and
    # values on the x87 stack, checking both after every switch.
    forever95_build_pe_fixture(
        NAME app_x87
        SOURCE app_x87.c
        DEF kernel32_x87.def
        EXPORTS app_sched_exports.def
        PROFILE minimal
        OUT_VARIABLE x87_fixture)
    set(FOREVER95_APP_X87_FIXTURE "${x87_fixture}")

    forever95_add_qemu_test(
        NAME sched.x87
        ALSO_CPU 486
        APP "${FOREVER95_APP_X87_FIXTURE}"
        LABELS "sched;thread"
        EXPECT
            "TEST_BEGIN: sched.x87"
            "DEBUG: x87 run=2"
            "CHECK: sched_exited PASS"
            "CHECK: sched_switched PASS"
            "CHECK: sched_worker_exit PASS"
            "CHECK: x87_clean_start PASS"
            "CHECK: x87_control PASS"
            "CHECK: x87_stack PASS"
            "CHECK: x87_rounding PASS"
            "CHECK: x87_argument PASS"
            "CHECK: x87_emptied PASS"
            "CHECK: sched_threads_destroyed PASS"
            "CHECK: sched_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    # TG17's preemption (spec section 18.7): threads that never call the
    # kernel, each until the other has visibly run while it spun, so only the
    # timer can get either of them there. Two builds keep their own sentinel
    # at the same address, for the test with two processes.
    foreach(spin_side "a|0x11111111" "b|0x22222222")
        string(REPLACE "|" ";" spin_fields "${spin_side}")
        list(GET spin_fields 0 spin_name)
        list(GET spin_fields 1 spin_sentinel)

        forever95_build_pe_fixture(
            NAME app_spin_${spin_name}
            SOURCE app_spin.c
            DEF kernel32_spin.def
            EXPORTS app_sched_exports.def
            PROFILE minimal
            DEFINES SENTINEL=${spin_sentinel}UL
            OUT_VARIABLE spin_fixture)
        set(FOREVER95_APP_SPIN_${spin_name}_FIXTURE "${spin_fixture}")
    endforeach()

    forever95_add_qemu_test(
        NAME sched.preempt
        APP "${FOREVER95_APP_SPIN_a_FIXTURE}"
        LABELS "sched;thread"
        EXPECT
            "TEST_BEGIN: sched.preempt"
            "CHECK: sched_exited PASS"
            "CHECK: sched_no_yields PASS"
            "CHECK: sched_preempted PASS"
            "CHECK: sched_round_robin PASS"
            "CHECK: timer_kernel_ticks PASS"
            "CHECK: syscall_on_kernel_stack PASS"
            "CHECK: sched_same_space PASS"
            "CHECK: spin_progress PASS"
            "CHECK: spin_registers PASS"
            "CHECK: spin_block PASS"
            "CHECK: spin_sentinel PASS"
            "CHECK: spin_argument PASS"
            "CHECK: sched_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    forever95_add_qemu_test(
        NAME sched.preempt_processes
        ALSO_CPU 486
        APP "${FOREVER95_APP_SPIN_a_FIXTURE}"
        NEXT_APP "${FOREVER95_APP_SPIN_b_FIXTURE}"
        LABELS "sched;thread;process;mm"
        EXPECT
            "TEST_BEGIN: sched.preempt_processes"
            "CHECK: sched_exited PASS"
            "CHECK: sched_no_yields PASS"
            "CHECK: sched_preempted PASS"
            "CHECK: sched_round_robin PASS"
            "CHECK: timer_kernel_ticks PASS"
            "CHECK: syscall_on_kernel_stack PASS"
            "CHECK: sched_cr3_switches PASS"
            "CHECK: sched_same_va PASS"
            "CHECK: spin_progress PASS"
            "CHECK: spin_registers PASS"
            "CHECK: spin_block PASS"
            "CHECK: spin_sentinel PASS"
            "CHECK: spin_argument PASS"
            "CHECK: sched_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:"
            "CHECK: spin_sentinel FAIL"
            "CHECK: spin_registers FAIL")

    # The x87 program again, spinning where it yielded: every switch that
    # has to keep a thread's x87 state is the timer's.
    forever95_build_pe_fixture(
        NAME app_x87_preempt
        SOURCE app_x87.c
        DEF kernel32_x87.def
        EXPORTS app_sched_exports.def
        PROFILE minimal
        DEFINES PREEMPT
        OUT_VARIABLE x87_preempt_fixture)

    forever95_add_qemu_test(
        NAME sched.x87_preempt
        APP "${x87_preempt_fixture}"
        LABELS "sched;thread"
        EXPECT
            "TEST_BEGIN: sched.x87_preempt"
            "DEBUG: x87 run=2"
            "CHECK: sched_exited PASS"
            "CHECK: sched_no_yields PASS"
            "CHECK: sched_worker_exit PASS"
            "CHECK: x87_clean_start PASS"
            "CHECK: x87_control PASS"
            "CHECK: x87_stack PASS"
            "CHECK: x87_rounding PASS"
            "CHECK: x87_argument PASS"
            "CHECK: x87_emptied PASS"
            "CHECK: sched_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    # TG17's block and wake (spec section 11.6): the primary thread blocks
    # until the worker returns, or the worker ends the process with the
    # primary still blocked.
    foreach(wait_variant "wait|" "exit_while_blocked|EXIT_WHILE_BLOCKED")
        string(REPLACE "|" ";" wait_fields "${wait_variant}")
        list(GET wait_fields 0 wait_name)
        list(LENGTH wait_fields wait_fields_len)
        set(wait_defines "")
        if(wait_fields_len GREATER 1)
            list(GET wait_fields 1 wait_defines)
        endif()

        forever95_build_pe_fixture(
            NAME app_${wait_name}
            SOURCE app_wait.c
            DEF kernel32_wait.def
            EXPORTS app_sched_exports.def
            PROFILE minimal
            DEFINES ${wait_defines}
            OUT_VARIABLE wait_fixture)
        set(FOREVER95_APP_WAIT_${wait_name}_FIXTURE "${wait_fixture}")
    endforeach()

    forever95_add_qemu_test(
        NAME sched.wait
        ALSO_CPU 486
        APP "${FOREVER95_APP_WAIT_wait_FIXTURE}"
        LABELS "sched;thread"
        EXPECT
            "TEST_BEGIN: sched.wait"
            "CHECK: sched_exited PASS"
            "CHECK: sched_round_robin PASS"
            "CHECK: sched_blocked_woken PASS"
            "CHECK: wait_refused PASS"
            "CHECK: wait_result PASS"
            "CHECK: wait_ended PASS"
            "CHECK: wait_held PASS"
            "CHECK: sched_threads_destroyed PASS"
            "CHECK: sched_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    forever95_add_qemu_test(
        NAME sched.exit_while_blocked
        APP "${FOREVER95_APP_WAIT_exit_while_blocked_FIXTURE}"
        LABELS "sched;thread;process"
        EXPECT
            "TEST_BEGIN: sched.exit_while_blocked"
            "CHECK: sched_exited PASS"
            "CHECK: sched_round_robin PASS"
            "CHECK: sched_worker_bits PASS"
            "CHECK: sched_blocked_stopped PASS"
            "CHECK: sched_threads_destroyed PASS"
            "CHECK: sched_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    # TG17's timer (spec section 11.4): the PIT ticks while a program spins,
    # and never finds the kernel running.
    forever95_build_pe_fixture(
        NAME app_ticks
        SOURCE app_ticks.c
        DEF kernel32_ticks.def
        PROFILE minimal
        OUT_VARIABLE ticks_fixture)

    forever95_add_qemu_test(
        NAME timer.tick
        ALSO_CPU 486
        APP "${ticks_fixture}"
        LABELS "sched"
        EXPECT
            "TEST_BEGIN: timer.tick"
            "CHECK: timer_program_advanced PASS"
            "CHECK: timer_program_monotonic PASS"
            "CHECK: timer_ticks PASS"
            "CHECK: timer_kernel_ticks PASS"
            "CHECK: timer_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    # TG18's Win32 threads (spec section 12.1): a program makes, waits for and
    # ends its own threads through KERNEL32. The SPIN build waits by spinning,
    # so only preemption moves it on; the EXIT_LAST build ends its primary
    # thread first, and the process with its last one.
    foreach(threads_variant "threads|kernel32_threads.def|" "threads_spin|kernel32_threads.def|SPIN"
            "threads_last|kernel32_threads_last.def|EXIT_LAST")
        string(REPLACE "|" ";" threads_fields "${threads_variant}")
        list(GET threads_fields 0 threads_name)
        list(GET threads_fields 1 threads_def)
        list(LENGTH threads_fields threads_fields_len)
        set(threads_defines "")
        if(threads_fields_len GREATER 2)
            list(GET threads_fields 2 threads_defines)
        endif()

        forever95_build_pe_fixture(
            NAME app_${threads_name}
            SOURCE app_threads.c
            DEF ${threads_def}
            PROFILE minimal
            DEFINES ${threads_defines}
            OUT_VARIABLE threads_fixture)
        set(FOREVER95_APP_${threads_name}_FIXTURE "${threads_fixture}")
    endforeach()

    forever95_add_qemu_test(
        NAME thread.api
        ALSO_CPU 486
        APP "${FOREVER95_APP_threads_FIXTURE}"
        LABELS "thread;win32"
        EXPECT
            "TEST_BEGIN: thread.api"
            "CHECK: thread_exited PASS"
            "CHECK: threads_created PASS"
            "CHECK: threads_argument PASS"
            "CHECK: threads_stacks PASS"
            "CHECK: threads_still_active PASS"
            "CHECK: threads_exit_code PASS"
            "CHECK: threads_exit_thread PASS"
            "CHECK: threads_bad_handle PASS"
            "CHECK: threads_flags PASS"
            "CHECK: threads_cycles PASS"
            "CHECK: thread_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    forever95_add_qemu_test(
        NAME thread.exit_last
        APP "${FOREVER95_APP_threads_last_FIXTURE}"
        LABELS "thread;win32"
        EXPECT
            "TEST_BEGIN: thread.exit_last"
            "CHECK: thread_exited PASS"
            "CHECK: thread_primary_ended PASS"
            "CHECK: thread_last_status PASS"
            "CHECK: thread_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    # TG18's timed waits (spec section 11.6): one only the timer can end,
    # with every thread blocked and the kernel idle meanwhile.
    forever95_build_pe_fixture(
        NAME app_timeout
        SOURCE app_timeout.c
        DEF kernel32_timeout.def
        PROFILE minimal
        OUT_VARIABLE timeout_fixture)

    forever95_add_qemu_test(
        NAME thread.timeout
        ALSO_CPU 486
        APP "${timeout_fixture}"
        LABELS "thread;sched;win32"
        EXPECT
            "TEST_BEGIN: thread.timeout"
            "CHECK: thread_exited PASS"
            "CHECK: sched_idled PASS"
            "CHECK: sched_timed_out PASS"
            "CHECK: timer_kernel_ticks PASS"
            "CHECK: timeout_polled PASS"
            "CHECK: timeout_expired PASS"
            "CHECK: timeout_waited PASS"
            "CHECK: timeout_still_active PASS"
            "CHECK: timeout_signalled PASS"
            "CHECK: sleep_slept PASS"
            "CHECK: sleep_tick_count PASS"
            "CHECK: sleep_zero PASS"
            "CHECK: sleep_order PASS"
            "CHECK: thread_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    # TG18's TLS (spec section 12.2): two threads, the same slots, values of
    # their own, kept across yields and preemption.
    forever95_build_pe_fixture(
        NAME app_tls
        SOURCE app_tls.c
        DEF kernel32_tls.def
        PROFILE minimal
        OUT_VARIABLE tls_fixture)

    forever95_add_qemu_test(
        NAME thread.tls
        ALSO_CPU 486
        APP "${tls_fixture}"
        LABELS "thread;win32"
        EXPECT
            "TEST_BEGIN: thread.tls"
            "CHECK: thread_exited PASS"
            "CHECK: tls_allocated PASS"
            "CHECK: tls_new_thread_zero PASS"
            "CHECK: tls_per_thread PASS"
            "CHECK: tls_realloc_zero PASS"
            "CHECK: tls_bad_index PASS"
            "CHECK: tls_last_error PASS"
            "CHECK: tls_exhausted PASS"
            "CHECK: thread_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    # TG20's copy discipline: what the kernel copied in from a program
    # survives the program scribbling over it and freeing it from a callback
    # and from another thread, and the copy out checks its destination again.
    forever95_build_pe_fixture(
        NAME app_copy_probe
        SOURCE app_copy_probe.c
        DEF kernel32_copy_probe.def
        PROFILE minimal
        OUT_VARIABLE copy_probe_fixture)

    forever95_add_qemu_test(
        NAME user.copy_lifetime
        ALSO_CPU 486
        APP "${copy_probe_fixture}"
        LABELS "mm;thread;win32"
        EXPECT
            "TEST_BEGIN: user.copy_lifetime"
            "CHECK: thread_exited PASS"
            "CHECK: copy_survives_callback PASS"
            "CHECK: copy_survives_block PASS"
            "CHECK: copy_out_revalidated PASS"
            "CHECK: copy_in_refused PASS"
            "CHECK: thread_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    # TG20's handle generations: a thread handle's slot is reused, and the
    # closed value names nothing rather than the thread there now.
    forever95_build_pe_fixture(
        NAME app_handle_stale
        SOURCE app_handle_stale.c
        DEF kernel32_handle_stale.def
        PROFILE minimal
        OUT_VARIABLE handle_stale_fixture)

    forever95_add_qemu_test(
        NAME handle.stale
        ALSO_CPU 486
        APP "${handle_stale_fixture}"
        LABELS "thread;win32"
        EXPECT
            "TEST_BEGIN: handle.stale"
            "CHECK: thread_exited PASS"
            "CHECK: handle_slot_reused PASS"
            "CHECK: handle_value_distinct PASS"
            "CHECK: handle_stale_refused PASS"
            "CHECK: handle_new_works PASS"
            "CHECK: handle_type_checked PASS"
            "CHECK: thread_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    # TG18's critical sections (spec section 12.3): two threads adding to one
    # counter with a yield between each read and its write, and nothing lost.
    forever95_build_pe_fixture(
        NAME app_critsec
        SOURCE app_critsec.c
        DEF kernel32_critsec.def
        PROFILE minimal
        OUT_VARIABLE critsec_fixture)

    forever95_add_qemu_test(
        NAME thread.critsec
        ALSO_CPU 486
        APP "${critsec_fixture}"
        LABELS "thread;win32"
        EXPECT
            "TEST_BEGIN: thread.critsec"
            "CHECK: thread_exited PASS"
            "CHECK: critsec_initialized PASS"
            "CHECK: critsec_exclusive PASS"
            "CHECK: critsec_recursion PASS"
            "CHECK: critsec_fields PASS"
            "CHECK: critsec_not_owner PASS"
            "CHECK: critsec_freed PASS"
            "CHECK: critsec_deleted PASS"
            "CHECK: critsec_reinitialized PASS"
            "CHECK: critsec_contended PASS"
            "CHECK: sections_released PASS"
            "CHECK: thread_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    forever95_add_qemu_test(
        NAME thread.processes
        APP "${FOREVER95_APP_threads_spin_FIXTURE}"
        NEXT_APP "${FOREVER95_APP_threads_spin_FIXTURE}"
        LABELS "thread;sched;process"
        EXPECT
            "TEST_BEGIN: thread.processes"
            "CHECK: sched_preempted PASS"
            "CHECK: thread_processes_interleaved PASS"
            "CHECK: thread_exited PASS"
            "CHECK: threads_created PASS"
            "CHECK: threads_argument PASS"
            "CHECK: threads_stacks PASS"
            "CHECK: threads_still_active PASS"
            "CHECK: threads_exit_code PASS"
            "CHECK: threads_exit_thread PASS"
            "CHECK: threads_bad_handle PASS"
            "CHECK: threads_flags PASS"
            "CHECK: threads_cycles PASS"
            "CHECK: thread_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    # TG18's acceptance (spec section 19): a bad thread cannot damage kernel
    # pages or another process. A CreateThread worker writes to the kernel's
    # image while the spinning thread program runs next to it. Which of the
    # two creates its worker first is the timer's call, so the TID is not
    # asserted; error 7 is a user write to a present supervisor page.
    forever95_build_pe_fixture(
        NAME app_thread_fault
        SOURCE app_thread_fault.c
        DEF kernel32_thread_fault.def
        PROFILE minimal
        OUT_VARIABLE thread_fault_fixture)

    forever95_add_qemu_test(
        NAME thread.fault_isolated
        APP "${thread_fault_fixture}"
        NEXT_APP "${FOREVER95_APP_threads_spin_FIXTURE}"
        LABELS "thread;process;mm"
        EXPECT
            "TEST_BEGIN: thread.fault_isolated"
            "CHECK: fault_target_is_kernel PASS"
            "USER_EXCEPTION: pid=1 tid="
            "vector=0E eip="
            "error=00000007 cr2=C0100000"
            "PROCESS_EXIT: pid=1 reason=exception code=C0000005"
            "CHECK: thread_faulted PASS"
            "CHECK: thread_exited PASS"
            "CHECK: threads_created PASS"
            "CHECK: threads_argument PASS"
            "CHECK: threads_stacks PASS"
            "CHECK: threads_still_active PASS"
            "CHECK: threads_exit_code PASS"
            "CHECK: threads_exit_thread PASS"
            "CHECK: threads_bad_handle PASS"
            "CHECK: threads_flags PASS"
            "CHECK: threads_cycles PASS"
            "CHECK: fault_kernel_intact PASS"
            "CHECK: boot_objects_intact PASS"
            "CHECK: thread_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # The protected-runtime specification's definition of done (section 26), in
    # one boot: preserved VC++ 2.0 code at CPL 3 with a DLL found through
    # GetProcAddress, page protection, a fault and a program after it, two
    # isolated processes at one address, preemption, x87 state per thread,
    # thread waits and exit codes, TLS, the preserved thread program, and one
    # that takes memory and gives it back. Every program is a module named
    # after its own file.
    forever95_historical_binary(FOREVER95_W95T_M03VPROT
        "w95tests/REF/OSR2/BIN/M03VPROT.EXE"
        "f71043dad63fd85356559a966f4cb0b044dc76b62148d63e4ef561a2dfa6c021")
    forever95_historical_binary(FOREVER95_W95T_T01THRD
        "w95tests/REF/OSR2/BIN/T01THRD.EXE"
        "a8b5818fa20bffd6b980c6a6f92769acc3d6ce3d34aafacbc2cbe865b7afbcbb")

    forever95_add_qemu_test(
        NAME finish.line
        APP "${FOREVER95_PLAIN_APP}"
        LIBRARIES
            "${FOREVER95_VC2_D02LOAD}"
            "${FOREVER95_VC2_D02LIB}"
            "${FOREVER95_W95T_M03VPROT}"
            "${FOREVER95_APP_RING3_NULL_FIXTURE}"
            "${FOREVER95_APP_ISOLATION_a_FIXTURE}"
            "${FOREVER95_APP_ISOLATION_b_FIXTURE}"
            "${FOREVER95_LIBINST_FIXTURE}"
            "${FOREVER95_APP_SPIN_a_FIXTURE}"
            "${FOREVER95_APP_X87_FIXTURE}"
            "${FOREVER95_APP_threads_FIXTURE}"
            "${tls_fixture}"
            "${FOREVER95_W95T_T01THRD}"
            "${FOREVER95_W95T_M01VALL}"
        LABELS "thread;process;sched;mm;historical"
        EXPECT
            "TEST_BEGIN: finish.line"
            "DEBUG: finish step=dll"
            "APP_STDOUT: W95T|D02LOAD|PASS|handle=0x10000000"
            "DEBUG: finish step=memory"
            "APP_STDOUT: W95T|M03VPROT|PASS"
            "DEBUG: finish step=fault"
            "USER_EXCEPTION: pid=3 tid=3 vector=0E"
            "PROCESS_EXIT: pid=3 reason=exception code=C0000005"
            "DEBUG: finish step=after_fault"
            "APP_STDOUT: W95T|P12LERR|PASS"
            "DEBUG: finish step=isolation"
            "CHECK: isolation_two_live PASS"
            "CHECK: isolation_same_va PASS"
            "CHECK: isolation_resumed PASS"
            "CHECK: isolation_dll_instance PASS"
            "CHECK: isolation_frames PASS"
            "DEBUG: finish step=preemption"
            "CHECK: sched_no_yields PASS"
            "CHECK: sched_preempted PASS"
            "CHECK: timer_kernel_ticks PASS"
            "CHECK: spin_progress PASS"
            "DEBUG: finish step=x87"
            "CHECK: x87_control PASS"
            "CHECK: x87_stack PASS"
            "CHECK: x87_rounding PASS"
            "DEBUG: finish step=threads"
            "CHECK: threads_exit_code PASS"
            "CHECK: threads_cycles PASS"
            "DEBUG: finish step=tls"
            "CHECK: tls_per_thread PASS"
            "DEBUG: finish step=t01thrd"
            "APP_STDOUT: W95T|T01THRD|PASS|thread_started=1|tid=0x"
            "DEBUG: finish step=last"
            "APP_STDOUT: W95T|M01VALL|PASS|base=0x"
            "CHECK: finish_ended PASS"
            "CHECK: thread_frames PASS"
            "CHECK: finish_frames PASS"
            "CHECK: boot_objects_intact PASS"
            "CHECK: sections_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_add_qemu_test(
        NAME process.pool_full
        APP "${FOREVER95_APP_FIXTURE}"
        LABELS "process;mm"
        EXPECT
            "TEST_BEGIN: process.pool_full"
            "DEBUG: spawned=16"
            "CHECK: pool_filled PASS"
            "PROCESS_SPAWN: refused reason=pool_full"
            "CHECK: pool_refused PASS"
            "CHECK: pool_frames PASS"
            "TEST_RESULT: PASS"
        REJECT
            "FAIL_REASON:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # The kernel without the test controller (ADR-063): it runs APP.EXE once,
    # says how it ended, and stops. Only the program's own markers can appear.
    forever95_add_runtime_test(
        NAME runtime.hello
        ALSO_CPU 486
        APP "${FOREVER95_PLAIN_APP}"
        LABELS "runtime;historical"
        EXPECT
            "BOOT: entered"
            "APP: entered"
            "APP_STDOUT: W95T|P12LERR|PASS"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done")

    forever95_add_runtime_test(
        NAME runtime.hello_direct
        DIRECT
        APP "${FOREVER95_PLAIN_APP}"
        LABELS "runtime;historical"
        EXPECT
            "APP_STDOUT: W95T|P12LERR|PASS"
            "APP_EXIT: 0"
            "RUN: done")

    forever95_add_runtime_test(
        NAME runtime.threads
        APP "${FOREVER95_W95T_T01THRD}"
        LABELS "runtime;thread;historical"
        EXPECT
            "APP_STDOUT: W95T|T01THRD|PASS|thread_started=1|tid=0x"
            "RUN: exited"
            "RUN: done")

    forever95_add_runtime_test(
        NAME runtime.fault
        APP "${FOREVER95_APP_RING3_NULL_FIXTURE}"
        LABELS "runtime;process"
        EXPECT
            "USER_EXCEPTION: pid=1 tid="
            "PROCESS_EXIT: pid=1 reason=exception code=C0000005"
            "RUN: faulted"
            "RUN: done")

    forever95_add_runtime_test(
        NAME runtime.raise
        APP "${FOREVER95_APP_RAISE_FIXTURE}"
        LABELS "runtime;win32"
        EXPECT
            "USER_EXCEPTION: pid=1 tid="
            " raised code=C000008E"
            "PROCESS_EXIT: pid=1 reason=exception code=C000008E"
            "RUN: faulted"
            "RUN: done"
        REJECT
            "APP_EXIT: 1"
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_add_runtime_test(
        NAME runtime.debugbreak
        APP "${FOREVER95_APP_DEBUGBREAK_FIXTURE}"
        LABELS "runtime;win32"
        EXPECT
            "USER_EXCEPTION: pid=1 tid="
            " vector=0D eip="
            " error=0000001A"
            "PROCESS_EXIT: pid=1 reason=exception code=80000003"
            "RUN: faulted"
            "RUN: done"
        REJECT
            "APP_EXIT: 1"
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_add_runtime_test(
        NAME runtime.critsec_bad
        APP "${FOREVER95_APP_CRITSEC_BAD_FIXTURE}"
        LABELS "runtime;win32;negative"
        EXPECT
            "USER_EXCEPTION: pid=1 tid="
            " raised code=C0000005"
            "PROCESS_EXIT: pid=1 reason=exception code=C0000005"
            "RUN: faulted"
            "RUN: done"
        REJECT
            "APP_EXIT: 1"
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_add_runtime_test(
        NAME runtime.no_app
        LABELS "runtime;negative"
        EXPECT
            "MODULE_COUNT: 0"
            "RUN: no APP.EXE module"
            "RUN: done")
endif()

# A Windows GUI program is loaded only by a kernel built with the GUI: a
# serial kernel refuses U09TIME as it always has. A GUI kernel runs it, and
# the preserved window programs are held to what Windows 95 recorded for them.
forever95_historical_binary(FOREVER95_W95T_U09TIME "w95tests/REF/OSR2/BIN/U09TIME.EXE"
    "5d4546de3095802f63cbc6cfc5ddf29124e999b0165ac82e7e37a3ef06a57be5")
if(FOREVER95_GUI)
    forever95_build_pe_fixture(
        NAME app_ldt
        SOURCE app_ldt.c
        DEF kernel32_ldt.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_LDT_FIXTURE)

    # ADR-267: a process's own descriptor table. 16-bit code entered through
    # it and back, what it refuses changing nothing, a frame's selectors kept
    # while their entries stand and nulled once cleared, a thread preempted in
    # 16-bit code going on there, the table grown twice, and a child with none
    # of it. Each check is the program's own (ADR-029).
    forever95_add_qemu_test(
        NAME gui.ldt
        APP "${FOREVER95_APP_LDT_FIXTURE}"
        LABELS "win32;gui"
        EXPECT
            "APP: entered"
            "CHECK: far_call PASS"
            "CHECK: rights PASS"
            "CHECK: refused PASS"
            "CHECK: all_or_none PASS"
            "CHECK: kept PASS"
            "CHECK: nulled PASS"
            "CHECK: preempted PASS"
            "CHECK: grown PASS"
            "CHECK: child PASS"
            "CHECK: space_destroyed PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "USER_EXCEPTION:"
            "APP: fault"
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_build_pe_fixture(
        NAME app_ldt_fault
        SOURCE app_ldt_fault.c
        DEF kernel32_ldt_fault.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_LDT_FAULT_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_ldt_fault_lost
        SOURCE app_ldt_fault.c
        DEF kernel32_ldt_fault.def
        PROFILE minimal
        DEFINES LOST_CASE=1
        OUT_VARIABLE FOREVER95_APP_LDT_FAULT_LOST_FIXTURE)

    # ADR-268: faults from 16-bit code on a 16-bit stack reach the program's
    # frames on the flat stack its thread block names, unprinted: INT 21h, a
    # privileged instruction and INT 3, each gone on from, the opcode read at
    # CS's base; INT 30h refused there as a closed gate (ADR-267); and a
    # thread whose CS another thread cleared, given its fault and going on once
    # its handler puts the entry back.
    forever95_add_qemu_test(
        NAME gui.ldt_fault
        APP "${FOREVER95_APP_LDT_FAULT_FIXTURE}"
        LABELS "win32;gui"
        EXPECT
            "APP: entered"
            "CHECK: int21 PASS"
            "CHECK: privileged PASS"
            "CHECK: breakpoint PASS"
            "CHECK: went_on PASS"
            "CHECK: stale_cs PASS"
            "CHECK: field PASS"
            "CHECK: gate PASS"
            "CHECK: space_destroyed PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "USER_EXCEPTION:"
            "APP: fault"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-268: the thread block names a flat stack outside the thread's own,
    # so INT 21h in 16-bit code cannot be delivered, and the process ends with
    # the fault's line.
    forever95_add_qemu_test(
        NAME gui.ldt_fault_lost
        SUITE k32.exitprocess
        APP "${FOREVER95_APP_LDT_FAULT_LOST_FIXTURE}"
        LABELS "win32;gui;negative"
        EXPECT_FAILURE
        EXPECT
            "APP: entered"
            "USER_EXCEPTION: pid=1 tid="
            " vector=0D"
            " error=0000010A"
            "PROCESS_EXIT: pid=1 reason=exception code=C0000005"
            "CHECK: exit_code FAIL"
        REJECT
            "TEST_RESULT: PASS"
            "APP_EXIT:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-276: the VM host's native backend, built from programs/vmhost into
    # the fixture, runs the fixture's own 16-bit code on the LDT: entries by
    # each convention, a call back into 16-bit code from inside one, Catch and
    # Throw, a selector freed under the code, and the run stopped; then the
    # code's faults, each served or stopping its run with the process alive.
    forever95_build_pe_fixture(
        NAME app_vm_pm16
        SOURCE app_vm_pm16.c
        DEF kernel32_vm_pm16.def
        PROFILE minimal
        INCLUDES "${CMAKE_SOURCE_DIR}/programs/vmhost/include" "${CMAKE_SOURCE_DIR}/programs/vmhost"
                 "${CMAKE_SOURCE_DIR}/programs/include" "${CMAKE_SOURCE_DIR}/kernel/arch/i386"
                 "${CMAKE_SOURCE_DIR}/kernel/arch/i386/vm86"
        SOURCES "${CMAKE_SOURCE_DIR}/programs/vmhost/cpu.c"
                "${CMAKE_SOURCE_DIR}/programs/vmhost/segments.c"
                "${CMAKE_SOURCE_DIR}/programs/vmhost/pm16.c"
                "${CMAKE_SOURCE_DIR}/kernel/arch/i386/ldt_check.c"
                "${CMAKE_SOURCE_DIR}/kernel/arch/i386/vm86/decode.c"
        OUT_VARIABLE FOREVER95_APP_VM_PM16_FIXTURE)

    forever95_add_qemu_test(
        NAME gui.vm_pm16
        APP "${FOREVER95_APP_VM_PM16_FIXTURE}"
        LABELS "win32;gui;win16"
        ALSO_CPU 486
        EXPECT
            "APP: entered"
            "CHECK: pm16_pascal PASS"
            "CHECK: pm16_register PASS"
            "CHECK: pm16_cdecl PASS"
            "CHECK: pm16_nested PASS"
            "CHECK: pm16_catch PASS"
            "CHECK: pm16_nulled PASS"
            "CHECK: pm16_stopped PASS"
            "CHECK: pm16_restored PASS"
            "CHECK: pm16_interrupts PASS"
            "CHECK: pm16_flag PASS"
            "CHECK: pm16_ports PASS"
            "CHECK: pm16_halt PASS"
            "CHECK: pm16_deep PASS"
            "CHECK: pm16_divide PASS"
            "CHECK: pm16_exhausted PASS"
            "CHECK: space_destroyed PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "K32_UNIMPLEMENTED:"
            "USER_EXCEPTION:"
            "APP: fault"
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_add_w95t_test(U09TIME
        "5d4546de3095802f63cbc6cfc5ddf29124e999b0165ac82e7e37a3ef06a57be5")
    forever95_add_w95t_test(U01EMPTY
        "6d7610e687fd7888e126f0496119e11acb37acaaf58fc30fa6367fdd3a28a3de")
    forever95_add_w95t_test(U02PAINT
        "32e5601e7dea9ff0d3db8e58137bb713b5dbd6eb7e0f4a513de7140ed0330d9e"
        ALSO_CPU 486)
    # MoveWindow and GetWindowRect from inside WM_CREATE, before the window
    # is shown.
    forever95_add_w95t_test(U04GEOM
        "201cb6b5db10fbe2265c45f7b29f9dab668c2598ed7053b0fa2826607ea4f8c8")
    # A STATIC child made from inside WM_CREATE, before its parent is shown.
    forever95_add_w95t_test(U05CHILD
        "7e67eef20d81f7da49cb28a624ffcfe39f98921a504ab9348020a718b2268fa3")
    # A push button child; with /auto nobody clicks it, on Windows 95 either.
    forever95_add_w95t_test(U06BUTN
        "2193d7817fae4c1c5b1e93da38ebd3a963e50cc8a0899c4254dec68fa4ae7941")
    # A push button, and SetWindowTextA on the parent from inside WM_CREATE.
    forever95_add_w95t_test(U07BCMD
        "f32a7973f4f2ae09bc6a337005fb8e0e0e87eaa02512d6f0e8516a56edad0097")

    # The unchanged U06BUTN, without /auto, is clicked by the host: it exits 0
    # only if its button told it BN_CLICKED, and 1 when nothing touched it.
    forever95_historical_binary(FOREVER95_W95T_U06BUTN "w95tests/REF/OSR2/BIN/U06BUTN.EXE"
        "2193d7817fae4c1c5b1e93da38ebd3a963e50cc8a0899c4254dec68fa4ae7941")
    set(click_expect
        "CHECK: click_program_waited PASS"
        "CHECK: click_program_waited_again PASS"
        "CHECK: click_close_requested PASS"
        "CHECK: click_program_exited PASS"
        "CHECK: gui_released PASS"
        "TEST_RESULT: PASS")
    forever95_add_qemu_test(
        NAME gui.click_button
        SUITE gui.click
        DIRECT
        ALSO_CPU 486
        APP "${FOREVER95_W95T_U06BUTN}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/click_u06butn.script"
        LABELS "gui;input"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=U06BUTN"
            "GUI_FRAME_HASH: scene=click fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_CLICK_BUTTON_SHA256}"
            "APP_EXIT: 0"
            ${click_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    # U07BCMD counts its button's clicks in its own title.
    forever95_historical_binary(FOREVER95_W95T_U07BCMD "w95tests/REF/OSR2/BIN/U07BCMD.EXE"
        "f32a7973f4f2ae09bc6a337005fb8e0e0e87eaa02512d6f0e8516a56edad0097")
    forever95_add_qemu_test(
        NAME gui.click_count
        SUITE gui.click
        DIRECT
        ALSO_CPU 486
        APP "${FOREVER95_W95T_U07BCMD}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/click_u07bcmd_twice.script"
        LABELS "gui;input"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=Clicks: 2"
            "GUI_FRAME_HASH: scene=click fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_CLICK_COUNT_SHA256}"
            "APP_EXIT: 0"
            ${click_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    # A window moved and sized with the mouse (ADR-095): U02PAINT's caption
    # dragged, and its corner, each held to its frame.
    forever95_historical_binary(FOREVER95_W95T_U02PAINT_HAND "w95tests/REF/OSR2/BIN/U02PAINT.EXE"
        "32e5601e7dea9ff0d3db8e58137bb713b5dbd6eb7e0f4a513de7140ed0330d9e")
    set(window_expect
        "APP_EXIT: 0"
        "CHECK: click_program_waited PASS"
        "CHECK: click_program_waited_again PASS"
        "CHECK: click_close_requested PASS"
        "CHECK: click_program_exited PASS"
        "CHECK: gui_released PASS"
        "TEST_RESULT: PASS")
    forever95_add_qemu_test(
        NAME gui.drag
        SUITE gui.window
        DIRECT
        ALSO_CPU 486
        APP "${FOREVER95_W95T_U02PAINT_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/drag_u02paint.script"
        LABELS "gui;input"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=U02PAINT"
            "GUI_FRAME_HASH: scene=window fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_DRAG_SHA256}"
            ${window_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.drag_screendump
        SUITE gui.window_screendump
        APP "${FOREVER95_W95T_U02PAINT_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/drag_u02paint.script"
        SCREENDUMP "${FOREVER95_SCENE_DRAG_SHA256}"
        LABELS "gui;gfx;input"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_TOP_WINDOW: title=U02PAINT"
            "GUI_FRAME_READY: scene=window"
            ${window_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.size_screendump
        SUITE gui.window_screendump
        APP "${FOREVER95_W95T_U02PAINT_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/size_u02paint.script"
        SCREENDUMP "${FOREVER95_SCENE_SIZE_SHA256}"
        LABELS "gui;gfx;input"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_TOP_WINDOW: title=U02PAINT"
            "GUI_FRAME_READY: scene=window"
            ${window_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.size
        SUITE gui.window
        DIRECT
        ALSO_CPU 486
        APP "${FOREVER95_W95T_U02PAINT_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/size_u02paint.script"
        LABELS "gui;input"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=U02PAINT"
            "GUI_FRAME_HASH: scene=window fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_SIZE_SHA256}"
            ${window_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    # A window closed with the mouse or the keyboard (ADR-096): the unchanged
    # U01EMPTY's close box clicked, and Alt+F4, each ending it with exit code
    # 0; its close box pressed and let go elsewhere, which leaves it be; and
    # U02PAINT maximized by its button, then restored by its own.
    forever95_historical_binary(FOREVER95_W95T_U01EMPTY_HAND "w95tests/REF/OSR2/BIN/U01EMPTY.EXE"
        "6d7610e687fd7888e126f0496119e11acb37acaaf58fc30fa6367fdd3a28a3de")
    set(close_expect
        "CHECK: close_program_waited PASS"
        "CHECK: close_program_exited PASS"
        "CHECK: close_no_window_left PASS"
        "APP_EXIT: 0"
        "CHECK: gui_released PASS"
        "TEST_RESULT: PASS")
    forever95_add_qemu_test(
        NAME gui.close_box
        SUITE gui.close
        DIRECT
        ALSO_CPU 486
        APP "${FOREVER95_W95T_U01EMPTY_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/close_u01empty.script"
        LABELS "gui;input"
        EXPECT
            "INPUT_READY:"
            ${close_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.close_alt_f4
        SUITE gui.close
        DIRECT
        APP "${FOREVER95_W95T_U01EMPTY_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/altf4_u01empty.script"
        LABELS "gui;input"
        EXPECT
            "INPUT_READY:"
            ${close_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.close_miss
        SUITE gui.window
        DIRECT
        APP "${FOREVER95_W95T_U01EMPTY_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/close_miss_u01empty.script"
        LABELS "gui;input"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=U01EMPTY"
            "GUI_FRAME_HASH: scene=window fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_CLOSE_MISS_SHA256}"
            ${window_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.maximize
        SUITE gui.window
        DIRECT
        ALSO_CPU 486
        APP "${FOREVER95_W95T_U02PAINT_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/maximize_u02paint.script"
        LABELS "gui;input"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=U02PAINT"
            "GUI_FRAME_HASH: scene=window fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_MAXIMIZE_SHA256}"
            ${window_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.maximize_screendump
        SUITE gui.window_screendump
        APP "${FOREVER95_W95T_U02PAINT_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/maximize_u02paint.script"
        SCREENDUMP "${FOREVER95_SCENE_MAXIMIZE_SHA256}"
        LABELS "gui;gfx;input"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_TOP_WINDOW: title=U02PAINT"
            "GUI_FRAME_READY: scene=window"
            ${window_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.restore
        SUITE gui.window
        DIRECT
        APP "${FOREVER95_W95T_U02PAINT_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/restore_u02paint.script"
        LABELS "gui;input"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=U02PAINT"
            "GUI_FRAME_HASH: scene=window fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_RESTORE_SHA256}"
            ${window_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    # A form (ADR-097, ADR-098): the unchanged U11FORM typed into and its
    # default button pressed with Enter, its frame pinned; and Escape, which
    # presses Cancel and ends it.
    forever95_historical_binary(FOREVER95_W95T_U11FORM_HAND "w95tests/REF/OSR2/BIN/U11FORM.EXE"
        "1848aa3927fe4e03443154237d4c733fa0d200021846001be5ca11618fd59b5c")
    forever95_add_qemu_test(
        NAME gui.form
        SUITE gui.window
        DIRECT
        ALSO_CPU 486
        APP "${FOREVER95_W95T_U11FORM_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/form_u11form.script"
        LABELS "gui;input"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=Forever95"
            "GUI_FRAME_HASH: scene=window fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_FORM_SHA256}"
            ${window_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.form_screendump
        SUITE gui.window_screendump
        APP "${FOREVER95_W95T_U11FORM_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/form_u11form.script"
        SCREENDUMP "${FOREVER95_SCENE_FORM_SHA256}"
        LABELS "gui;gfx;input"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_TOP_WINDOW: title=Forever95"
            "GUI_FRAME_READY: scene=window"
            ${window_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    # The pointer over U11FORM's text box takes the I-beam, and out on the bare
    # desktop it is the arrow again (ADR-150, PROVISIONAL: the desktop's arrow
    # was never read back).
    forever95_add_qemu_test(
        NAME gui.cursor_desktop
        SUITE gui.window
        DIRECT
        ALSO_CPU 486
        APP "${FOREVER95_W95T_U11FORM_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/cursor_desktop_u11form.script"
        LABELS "gui;input"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=Forever95"
            "GUI_FRAME_HASH: scene=window fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_CURSOR_DESKTOP_SHA256}"
            ${window_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.cursor_desktop_screendump
        SUITE gui.window_screendump
        APP "${FOREVER95_W95T_U11FORM_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/cursor_desktop_u11form.script"
        SCREENDUMP "${FOREVER95_SCENE_CURSOR_DESKTOP_SHA256}"
        LABELS "gui;gfx;input"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_TOP_WINDOW: title=Forever95"
            "GUI_FRAME_READY: scene=window"
            ${window_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.form_escape
        SUITE gui.close
        DIRECT
        APP "${FOREVER95_W95T_U11FORM_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/form_escape_u11form.script"
        LABELS "gui;input"
        EXPECT
            "INPUT_READY:"
            ${close_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    # For a person to boot and try: the runtime kernel runs the unchanged
    # U11FORM, which waits for them.
    forever95_add_hand_image(
        NAME hand.u11form
        APP "${FOREVER95_W95T_U11FORM_HAND}"
        INIT)

    # Space clicks the button that has the focus, as a click on it does.
    forever95_add_qemu_test(
        NAME gui.key_button
        SUITE gui.click
        DIRECT
        APP "${FOREVER95_W95T_U07BCMD}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/click_space_u07bcmd.script"
        LABELS "gui;input"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=Clicks: 2"
            "APP_EXIT: 0"
            ${click_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    # The same on the screen GRUB set up, held for QEMU's own screenshot.
    forever95_add_qemu_test(
        NAME gui.click_screendump
        SUITE gui.click_screendump
        APP "${FOREVER95_W95T_U07BCMD}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/click_u07bcmd_twice.script"
        SCREENDUMP "${FOREVER95_SCENE_CLICK_COUNT_SHA256}"
        LABELS "gui;gfx;input"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_TOP_WINDOW: title=Clicks: 2"
            "GUI_FRAME_READY: scene=click"
            "APP_EXIT: 0"
            ${click_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    # For a person to boot and click: the runtime kernel runs the unchanged
    # U07BCMD, which waits for them, counting its button's clicks in its
    # title. Nothing tests it; the tests above do the same with the host's
    # clicks.
    forever95_add_hand_image(
        NAME hand.u07bcmd
        APP "${FOREVER95_W95T_U07BCMD}"
        INIT)
    forever95_add_qemu_test(
        NAME gui.click_none
        SUITE gui.click
        DIRECT
        APP "${FOREVER95_W95T_U06BUTN}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/nothing.script"
        LABELS "gui;input"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=U06BUTN"
            "APP_EXIT: 1"
            ${click_expect}
        REJECT ${FOREVER95_W95T_REJECT})

    # The first program that takes typed input: U10KEY puts what it is typed
    # in its title. With /auto nobody types, on Windows 95 either.
    forever95_add_w95t_test(U10KEY
        "0930441440c1db3d1157aa3b048e74963519ed3b6f51f07efe1696eb25f02ad8")
    # Without /auto the host types into it. Each key reaches its window as
    # WM_KEYDOWN, TranslateMessage makes the WM_CHAR, then WM_KEYUP comes,
    # and the program exits 0 only if it saw that order and typed something.
    forever95_historical_binary(FOREVER95_W95T_U10KEY "w95tests/REF/OSR2/BIN/U10KEY.EXE"
        "0930441440c1db3d1157aa3b048e74963519ed3b6f51f07efe1696eb25f02ad8")
    forever95_add_qemu_test(
        NAME gui.type
        DIRECT
        ALSO_CPU 486
        APP "${FOREVER95_W95T_U10KEY}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/type_u10key.script"
        LABELS "gui;input"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=Hi!"
            "GUI_FRAME_HASH: scene=type fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_TYPE_SHA256}"
            "APP_STDOUT: W95T|U10KEY|PASS|downs=5|chars=3|ups=5|text=Hi!"
            "APP_EXIT: 0"
            ${click_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    # The same on the screen GRUB set up, held for QEMU's own screenshot.
    forever95_add_qemu_test(
        NAME gui.type_screendump
        APP "${FOREVER95_W95T_U10KEY}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/type_u10key.script"
        SCREENDUMP "${FOREVER95_SCENE_TYPE_SHA256}"
        LABELS "gui;gfx;input"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_TOP_WINDOW: title=Hi!"
            "GUI_FRAME_READY: scene=type"
            "APP_STDOUT: W95T|U10KEY|PASS|downs=5|chars=3|ups=5|text=Hi!"
            "APP_EXIT: 0"
            ${click_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    # Nothing typed, the program says so and exits 1.
    forever95_add_qemu_test(
        NAME gui.type_none
        SUITE gui.type
        DIRECT
        APP "${FOREVER95_W95T_U10KEY}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/nothing.script"
        LABELS "gui;input"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=U10KEY"
            "APP_STDOUT: W95T|U10KEY|FAIL|check=2|reason=typed|downs=0|chars=0|ups=0|text=-"
            "APP_EXIT: 1"
            ${click_expect}
        REJECT "PE_ERROR:" "K32_UNIMPLEMENTED:" "APP: fault" "PANIC:" "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    # Scene B (ADR-074): U02PAINT's desktop, window and text once everything
    # is painted, held to one hash whether it was drawn into a memfb on the
    # direct path, which has no screen, or onto the screen GRUB set up, where
    # QEMU's own screenshot has to agree.
    forever95_historical_binary(FOREVER95_W95T_U02PAINT "w95tests/REF/OSR2/BIN/U02PAINT.EXE"
        "32e5601e7dea9ff0d3db8e58137bb713b5dbd6eb7e0f4a513de7140ed0330d9e")
    set(scene_mvp1_expect
        "APP_STDOUT: W95T|U02PAINT|PASS"
        "APP_EXIT: 0"
        "GUI_FRAME_HASH: scene=mvp1 fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_MVP1_SHA256}"
        "CHECK: frame_captured PASS"
        "CHECK: process_exited PASS"
        "CHECK: gui_released PASS"
        "TEST_RESULT: PASS")
    forever95_add_qemu_test(
        NAME gui.frame
        DIRECT
        ALSO_CPU 486
        APP "${FOREVER95_W95T_U02PAINT}"
        ARGS "/auto"
        LABELS "gui;gfx"
        EXPECT
            "GUI: desktop memfb 640x480"
            ${scene_mvp1_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    # The kernel without the test controller waits while a window program
    # waits for its user, and routes what the user does: U06BUTN's button is
    # clicked before its own timer closes it, and it counts the click.
    forever95_add_runtime_test(
        NAME runtime.gui_click
        APP "${FOREVER95_W95T_U06BUTN}"
        ARGS "/auto"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/click_u06butn.script"
        INPUT_READY "RUN: waiting for input"
        LABELS "runtime;gui;historical;input"
        EXPECT
            "RUN: waiting for input"
            "APP_STDOUT: W95T|U06BUTN|PASS|clicks=1"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done")

    # The runtime kernel's user moves a window and closes it: U01EMPTY's
    # caption is dragged and then its close box clicked where it went, each
    # gesture's loop waiting for the next record as it comes (ADR-095).
    forever95_add_runtime_test(
        NAME runtime.gui_window
        APP "${FOREVER95_W95T_U01EMPTY_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/drag_close_u01empty.script"
        INPUT_READY "RUN: waiting for input"
        LABELS "runtime;gui;historical;input"
        EXPECT
            "RUN: waiting for input"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done")

    # Escape during a live drag leaves the window where it was: its close box
    # is still there to be clicked (ADR-095).
    forever95_add_runtime_test(
        NAME runtime.gui_window_escape
        APP "${FOREVER95_W95T_U01EMPTY_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/drag_escape_close_u01empty.script"
        INPUT_READY "RUN: waiting for input"
        LABELS "runtime;gui;historical;input"
        EXPECT
            "RUN: waiting for input"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done")

    # Escape during a live size puts the window back as it was, after the
    # pointer has grown it (Q32SBAR's Escape came before any movement).
    forever95_add_runtime_test(
        NAME runtime.gui_window_size_escape
        APP "${FOREVER95_W95T_U01EMPTY_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/size_escape_close_u01empty.script"
        INPUT_READY "RUN: waiting for input"
        LABELS "runtime;gui;historical;input"
        EXPECT
            "RUN: waiting for input"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done")

    # A click where no window is goes nowhere, and what follows it still
    # reaches its window: the close box ends the program.
    forever95_add_runtime_test(
        NAME runtime.gui_desktop_click
        APP "${FOREVER95_W95T_U01EMPTY_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/desktop_close_u01empty.script"
        INPUT_READY "RUN: waiting for input"
        LABELS "runtime;gui;historical;input"
        EXPECT
            "RUN: waiting for input"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done")

    # The runtime kernel's user fills in the form: "World" and Enter, then
    # Escape ends it, each key reaching the text box or the dialog keys as
    # it comes.
    forever95_add_runtime_test(
        NAME runtime.gui_form
        APP "${FOREVER95_W95T_U11FORM_HAND}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/form_runtime_u11form.script"
        INPUT_READY "RUN: waiting for input"
        LABELS "runtime;gui;historical;input"
        EXPECT
            "RUN: waiting for input"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done")

    # The runtime kernel waits for keys too: U10KEY, without /auto, is typed
    # into and ended by Enter, exiting 0 with the text it was given.
    forever95_add_runtime_test(
        NAME runtime.gui_type
        APP "${FOREVER95_W95T_U10KEY}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/type_enter_u10key.script"
        INPUT_READY "RUN: waiting for input"
        LABELS "runtime;gui;historical;input"
        EXPECT
            "RUN: waiting for input"
            "APP_STDOUT: W95T|U10KEY|PASS|downs=4|chars=3|ups=3|text=Hi"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done")
    # For a person to boot and type into: the runtime kernel runs the
    # unchanged U10KEY, whose title shows what is typed until Enter ends it.
    forever95_add_hand_image(
        NAME hand.u10key
        APP "${FOREVER95_W95T_U10KEY}"
        INIT)

    # Windows 95's own Calculator, copied by hand from an installation into
    # local/ and never committed. Nothing holds it to a verdict yet: the
    # image shows how far it gets for a person watching.
    # Windows 95's screenshots of its programs in fixed states (SHOTS.EXE,
    # B0 run 3, B1 run 4 and B2 run 5, the newest first), never committed:
    # the shots.* tests replay each state here and hold it to them, only in
    # the Windows 95 assets build, whose fonts, icons and cursors are the
    # ones in the pictures.
    set(FOREVER95_SHOTS_DIR "${PROJECT_SOURCE_DIR}/local/shots"
        CACHE PATH "Windows 95's screenshots, one directory per guest run")
    if(FOREVER95_WIN95_FONTS)
        set(shots_runs SHOTS "${FOREVER95_SHOTS_DIR}/run5" "${FOREVER95_SHOTS_DIR}/run4"
                       "${FOREVER95_SHOTS_DIR}/run3")
    else()
        set(shots_runs)
    endif()

    # Windows NT 4.0's FreeCell, Minesweeper and Solitaire, with NT 4.0's
    # CARDS.DLL, run the Windows 95 way: Windows 95's own MSVCRT40.DLL is
    # given to them under the name they import, MSVCRT.DLL, by the module
    # line alone. All of them are copied by hand from installations into
    # local/ and never committed (G1).
    set(FOREVER95_NT4_DIR "${PROJECT_SOURCE_DIR}/local/apps/nt4"
        CACHE PATH "Windows NT 4.0's FREECELL.EXE, WINMINE.EXE, SOL.EXE and CARDS.DLL")
    set(FOREVER95_MSVCRT40_DLL "${PROJECT_SOURCE_DIR}/local/sys/MSVCRT40.DLL"
        CACHE FILEPATH "Windows 95's MSVCRT40.DLL, the NT 4.0 games' C runtime")
    if(EXISTS "${FOREVER95_MSVCRT40_DLL}" AND EXISTS "${FOREVER95_NT4_DIR}/CARDS.DLL")
        set(games_dir "${CMAKE_CURRENT_BINARY_DIR}/games")
        file(MAKE_DIRECTORY "${games_dir}")
        configure_file("${FOREVER95_MSVCRT40_DLL}" "${games_dir}/MSVCRT.DLL" COPYONLY)
        set(games_libraries "${FOREVER95_NT4_DIR}/CARDS.DLL" "${games_dir}/MSVCRT.DLL")

        foreach(game IN ITEMS FREECELL WINMINE SOL)
            if(NOT EXISTS "${FOREVER95_NT4_DIR}/${game}.EXE")
                continue()
            endif()
            string(TOLOWER "${game}" game_name)
            if(game_name STREQUAL "sol")
                set(game_name solitaire)
            endif()
            forever95_add_hand_image(
                NAME hand.${game_name}
                APP "${FOREVER95_NT4_DIR}/${game}.EXE"
                LIBRARIES ${games_libraries}
                INIT)
            # The screenshots are of the program alone, as Windows 95's were.
            forever95_add_hand_image(
                NAME shots_image.${game_name}
                APP "${FOREVER95_NT4_DIR}/${game}.EXE"
                LIBRARIES ${games_libraries}
                SYSTEM c_drive)

            # Each game played by keys through the runtime kernel, as a person
            # would, and ended: FreeCell deals game #1 and resigns it.
            if(game STREQUAL "FREECELL")
                set(game_script freecell_game1)
            elseif(game STREQUAL "WINMINE")
                set(game_script winmine_new)
            else()
                set(game_script solitaire_deal)
            endif()
            forever95_add_runtime_test(
                NAME runtime.gui_${game_name}
                APP "${FOREVER95_NT4_DIR}/${game}.EXE"
                LIBRARIES ${games_libraries}
                INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/${game_script}.script"
                INPUT_READY "RUN: waiting for input"
                TIMEOUT 60
                LABELS "runtime;gui;input;games"
                EXPECT
                    "RUN: waiting for input"
                    "RUN: exited"
                    "APP_EXIT: 0"
                    "RUN: done")
            if(shots_runs)
                string(TOLOWER "${game}" steps_name)
                forever95_add_shots_test(NAME ${steps_name} IMAGE shots_image.${game_name} ${shots_runs})
            endif()
        endforeach()
    endif()

    set(FOREVER95_CALC_EXE "${PROJECT_SOURCE_DIR}/local/CALC.EXE"
        CACHE FILEPATH "Windows 95 CALC.EXE, for the hand.calc image")
    if(EXISTS "${FOREVER95_CALC_EXE}")
        forever95_add_hand_image(
            NAME hand.calc
            APP "${FOREVER95_CALC_EXE}"
            INIT)
        forever95_add_hand_image(
            NAME shots_image.calc
            APP "${FOREVER95_CALC_EXE}"
            SYSTEM c_drive)
        if(shots_runs)
            forever95_add_shots_test(NAME calc IMAGE shots_image.calc ${shots_runs})
            forever95_add_shots_test(NAME calc2 IMAGE shots_image.calc ${shots_runs})
        endif()

        # T8: INIT.EXE starts the Calculator as its shell, it is closed with
        # Alt+F4, and S typed into init's console window shuts down
        # (ADR-174).
        forever95_add_runtime_test(
            NAME runtime.init_calc
            INIT
            SHELL "${FOREVER95_CALC_EXE}"
            CONSOLE_VIEW
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/init_calc.script"
            INPUT_READY "RUN: waiting for input"
            LABELS "runtime;gui;input;calc"
            TIMEOUT 30
            EXPECT
                "INIT: starting CALC.EXE"
                "RUN: waiting for input"
                "INIT: CALC.EXE ended, exit code 0"
                "INIT: press R to start CALC.EXE again, S to shut down"
                "INIT: shutting down"
                "RUN: exited"
                "APP_EXIT: 0"
                "RUN: done"
            REJECT
                "APP: fault"
                "PANIC:")

        # The same Calculator used as a person would: sums clicked on its
        # painted keys and typed through its accelerators, its View menu, and
        # its Edit menu from the keyboard, each held to what its display shows
        # and to its frame. Closing it
        # quits its help too, so it exits with 0.
        # 12 + 30 = clicked, looked at before it was pinned.
        set(FOREVER95_SCENE_CALC_SHA256
            "4df2625b313c1be319ba84b25ecb974059858c48fbe2c72ad27236ab6e460ec7")
        foreach(calc_test IN ITEMS click keys menu keys_menu scientific)
            set(calc_suite gui.calc)
            if(calc_test STREQUAL "menu" OR calc_test STREQUAL "scientific")
                # Typed queued behind the switch: they reach the Scientific
                # view's own display.
                set(calc_suite gui.calc_scientific)
                set(calc_expect "GUI_CHILD_TEXT: id=0000019D text= 42.")
            elseif(calc_test STREQUAL "click")
                set(calc_expect "GUI_CHILD_TEXT: id=0000019E text= 42."
                    "GUI_FRAME_HASH: scene=calc fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_CALC_SHA256}")
            else()
                set(calc_expect "GUI_CHILD_TEXT: id=0000019E text= 42.")
            endif()
            forever95_add_qemu_test(
                NAME gui.calc_${calc_test}
                SUITE ${calc_suite}
                DIRECT
                APP "${FOREVER95_CALC_EXE}"
                INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/calc_${calc_test}.script"
                TIMEOUT 30
                LABELS "gui;input;calc"
                EXPECT
                    "INPUT_READY:"
                    "GUI_TOP_WINDOW: title=Calculator"
                    ${calc_expect}
                    "CHECK: click_program_exited PASS"
                    "APP_EXIT: 0"
                    "CHECK: gui_released PASS"
                    "TEST_RESULT: PASS"
                REJECT ${FOREVER95_W95T_REJECT})
        endforeach()
        # A right click on a button opens its "What's This?" menu, whose help
        # is not available; the box saying so is answered and typing goes on.
        forever95_add_qemu_test(
            NAME gui.calc_whats_this
            SUITE gui.calc
            DIRECT
            APP "${FOREVER95_CALC_EXE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/calc_whats_this.script"
            TIMEOUT 30
            LABELS "gui;input;calc"
            EXPECT
                "INPUT_READY:"
                "GUI_TOP_WINDOW: title=Calculator"
                "GUI_CHILD_TEXT: id=0000019E text= 42."
                "CHECK: click_program_exited PASS"
                "APP_EXIT: 0"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT ${FOREVER95_W95T_REJECT})
        # The Statistics box, a dialog with its own procedure and a list box:
        # opened, given two numbers with Dat, brought forward again with Sta
        # (SetFocus on an inactive window activates it), and closed by its close
        # box (WM_CLOSE, which its procedure answers by destroying it).
        # Between the Dat clicks 7 and 2 are typed, and Ave shows the
        # average of 0, 7 and 2 on the Scientific view's display.
        forever95_add_qemu_test(
            NAME gui.calc_stats
            SUITE gui.calc_scientific
            DIRECT
            APP "${FOREVER95_CALC_EXE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/calc_stats.script"
            TIMEOUT 30
            LABELS "gui;input;calc"
            EXPECT
                "INPUT_READY:"
                "GUI_TOP_WINDOW: title=Calculator"
                "GUI_CHILD_TEXT: id=0000019D text= 3."
                "CHECK: click_program_exited PASS"
                "APP_EXIT: 0"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT ${FOREVER95_W95T_REJECT})
        # Edit > Copy and Edit > Paste through their accelerators: 42 goes onto
        # the clipboard, the display is cleared, and pasting types it again.
        forever95_add_qemu_test(
            NAME gui.calc_paste
            SUITE gui.calc
            DIRECT
            APP "${FOREVER95_CALC_EXE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/calc_paste.script"
            TIMEOUT 30
            LABELS "gui;input;calc"
            EXPECT
                "INPUT_READY:"
                "GUI_TOP_WINDOW: title=Calculator"
                "GUI_CHILD_TEXT: id=0000019E text= 42."
                "CHECK: click_program_exited PASS"
                "APP_EXIT: 0"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT ${FOREVER95_W95T_REJECT})
        forever95_add_qemu_test(
            NAME gui.calc_screendump
            APP "${FOREVER95_CALC_EXE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/calc_click.script"
            SCREENDUMP "${FOREVER95_SCENE_CALC_SHA256}"
            TIMEOUT 30
            LABELS "gui;gfx;input;calc"
            EXPECT
                "GUI: desktop multiboot-fb"
                "GUI_CHILD_TEXT: id=0000019E text= 42."
                "GUI_FRAME_READY: scene=calc"
                "APP_EXIT: 0"
            REJECT ${FOREVER95_W95T_REJECT})
    endif()

    # The console window as Windows 95 drew it for Q57CON (K01 to K04): the
    # console shots program brings a console to those states with Q57CON's
    # calls, in the image the shots replay; nothing tests the image alone.
    forever95_build_pe_fixture(
        NAME app_console_shots
        SOURCE app_console_shots.c
        DEF kernel32_console_shots.def
        LIBRARIES user32_console_shots.def
        PROFILE minimal
        GUI
        OUT_VARIABLE console_shots_fixture)
    forever95_add_hand_image(
        NAME hand.console_k
        APP "${console_shots_fixture}"
        SYSTEM c_drive
        CONSOLE_VIEW)
    if(shots_runs)
        forever95_add_shots_test(NAME console_k IMAGE hand.console_k ${shots_runs})
    endif()

    # GALLERY, the common controls' gallery, for a person to try, with
    # Windows 95's own COMCTL32 (a local copy only, held to its bytes as
    # w95t.q48cca has it).
    forever95_local_binary(gallery_comctl32 "sys/COMCTL32.DLL"
        "414ad041beda71f38aadf843b18e994d2a5c1f18d606be4a40c893f971896dca")
    if(gallery_comctl32)
        forever95_historical_binary(gallery_exe "w95tests/REF/OSR2/BIN/GALLERY.EXE"
            "0224a7b4dfb6a9edad0c253726a7e3200c7b0f72f3a5b40c145e25069d65c9e1")
        forever95_add_hand_image(
            NAME hand.gallery
            APP "${gallery_exe}"
            LIBRARIES "${gallery_comctl32}"
            INIT)
    endif()

    # Windows 95's own Notepad, copied by hand into local/ and never
    # committed, as CALC.EXE is. Its dialogs are COMDLG32's cancelled ones
    # (ADR-111), so it opens the file its command line names and saves it
    # under that name. The image boots with C: and opens C:\README.TXT; the
    # tests type into it, read the box's text back and close it.
    set(FOREVER95_NOTEPAD_EXE "${PROJECT_SOURCE_DIR}/local/NOTEPAD.EXE"
        CACHE FILEPATH "Windows 95 NOTEPAD.EXE, for the hand.notepad image")
    if(EXISTS "${FOREVER95_NOTEPAD_EXE}")
        forever95_add_hand_image(
            NAME hand.notepad
            APP "${FOREVER95_NOTEPAD_EXE}"
            ARGS "C:\\README.TXT"
            INIT)
        forever95_add_hand_image(
            NAME shots_image.notepad
            APP "${FOREVER95_NOTEPAD_EXE}"
            SYSTEM c_drive)
        if(shots_runs)
            forever95_add_shots_test(NAME notepad IMAGE shots_image.notepad ${shots_runs})
        endif()

        # "Hi" in the text box, both its scroll bars disabled with nothing to
        # scroll, and the caret as high as a line of SYSTEM_FIXED_FONT, looked
        # at before it was pinned. Every Notepad scene was pinned again when
        # the box's corner, where its bars meet, began to show the size grip
        # (Windows 95 shot N01): those 63 pixels are all that changed.
        set(FOREVER95_SCENE_NOTEPAD_SHA256
            "cdbebe6f55c926fbe97e1550728731e985d6750ff049ec20740a3a53d6b642f5")

        forever95_add_qemu_test(
            NAME gui.notepad_start
            SUITE gui.notepad
            DIRECT
            APP "${FOREVER95_NOTEPAD_EXE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/notepad_start.script"
            TIMEOUT 30
            LABELS "gui;input;notepad"
            EXPECT
                "INPUT_READY:"
                "GUI_TOP_WINDOW: title=Untitled - Notepad"
                "GUI_CHILD_TEXT: id=0000000F text=Hi"
                "GUI_FRAME_HASH: scene=notepad fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_NOTEPAD_SHA256}"
                "CHECK: click_program_exited PASS"
                "APP_EXIT: 0"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT ${FOREVER95_W95T_REJECT})
        forever95_add_qemu_test(
            NAME gui.notepad_screendump
            APP "${FOREVER95_NOTEPAD_EXE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/notepad_start.script"
            SCREENDUMP "${FOREVER95_SCENE_NOTEPAD_SHA256}"
            TIMEOUT 30
            LABELS "gui;gfx;input;notepad"
            EXPECT
                "GUI: desktop multiboot-fb"
                "GUI_CHILD_TEXT: id=0000000F text=Hi"
                "GUI_FRAME_READY: scene=notepad"
                "APP_EXIT: 0"
            REJECT ${FOREVER95_W95T_REJECT})

        # Notepad's Ctrl+C and Ctrl+V: its Ctrl+V does nothing while its Edit
        # menu grays Paste, which it does while the clipboard holds no text.
        forever95_add_qemu_test(
            NAME gui.notepad_paste
            SUITE gui.notepad
            DIRECT
            APP "${FOREVER95_NOTEPAD_EXE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/notepad_paste.script"
            TIMEOUT 30
            LABELS "gui;input;notepad"
            EXPECT
                "INPUT_READY:"
                "GUI_TOP_WINDOW: title=Untitled - Notepad"
                "GUI_CHILD_TEXT: id=0000000F text=abcabcabc"
                "CHECK: click_program_exited PASS"
                "APP_EXIT: 0"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT ${FOREVER95_W95T_REJECT})

        # Notepad's own commands (NP5). Time/Date on a clock the test sets;
        # Undo by Ctrl+Z and Alt+Backspace, Select All from the menu, Delete;
        # File > New and File > Exit with the save prompt answered Cancel,
        # Yes (whose Save As box is cancelled, so the text stays) and No; and
        # F1, whose help box is answered before typing goes on. Find (NP6):
        # F3 opens the box, which finds down, and up with Match case, until
        # nothing is left to find and a message box says so. The text box's
        # context menu: Select All, Copy and Paste chosen from it. Its Edit
        # menu from the keyboard: Alt+E and a letter for each of them.
        set(notepad_answered_tests
            time "RTC 2026-10-31T13:05:09" "1:05 PM 10/31/26"
            edit - "two three."
            new - "keep1"
            new_no - "fresh"
            help - "a"
            find - "abc x1"
            find_up - "Abc Z"
            context - "abab"
            keys_menu - "abab")
        while(notepad_answered_tests)
            list(POP_FRONT notepad_answered_tests test_name test_rtc test_text)
            set(test_rtc_args "")
            if(NOT test_rtc STREQUAL "-")
                separate_arguments(test_rtc_args UNIX_COMMAND "${test_rtc}")
            endif()
            forever95_add_qemu_test(
                NAME gui.notepad_${test_name}
                SUITE gui.notepad
                DIRECT
                APP "${FOREVER95_NOTEPAD_EXE}"
                INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/notepad_${test_name}.script"
                ${test_rtc_args}
                TIMEOUT 30
                LABELS "gui;input;notepad"
                EXPECT
                    "INPUT_READY:"
                    "GUI_TOP_WINDOW: title=Untitled - Notepad"
                    "GUI_CHILD_TEXT: id=0000000F text=${test_text}"
                    "CHECK: click_program_exited PASS"
                    "APP_EXIT: 0"
                    "CHECK: gui_released PASS"
                    "TEST_RESULT: PASS"
                REJECT ${FOREVER95_W95T_REJECT})
        endwhile()

        # Notepad's Find box over the word it found (NP6). The frame was
        # looked at before it was pinned. Closing Notepad then takes the box
        # with it.
        set(FOREVER95_SCENE_NOTEPAD_FIND_SHA256
            "02db703b830cdb8db9b2e0d575c392e911e049f7f566d39a1704864962cf24e2")
        forever95_add_qemu_test(
            NAME gui.notepad_find_box
            SUITE gui.notepad_find_box
            DIRECT
            APP "${FOREVER95_NOTEPAD_EXE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/notepad_find_box.script"
            TIMEOUT 30
            LABELS "gui;input;notepad"
            EXPECT
                "INPUT_READY:"
                "GUI_TOP_WINDOW: title=Find"
                "GUI_FRAME_HASH: scene=notepad_find fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_NOTEPAD_FIND_SHA256}"
                "CHECK: click_program_exited PASS"
                "APP_EXIT: 0"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT ${FOREVER95_W95T_REJECT})
        forever95_add_qemu_test(
            NAME gui.notepad_find_box_screendump
            APP "${FOREVER95_NOTEPAD_EXE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/notepad_find_box.script"
            SCREENDUMP "${FOREVER95_SCENE_NOTEPAD_FIND_SHA256}"
            TIMEOUT 30
            LABELS "gui;gfx;input;notepad"
            EXPECT
                "GUI: desktop multiboot-fb"
                "GUI_TOP_WINDOW: title=Find"
                "GUI_FRAME_READY: scene=notepad_find"
                "APP_EXIT: 0"
            REJECT ${FOREVER95_W95T_REJECT})

        # File > Exit: Yes keeps Notepad up (its Save As box is cancelled),
        # No ends it.
        forever95_add_qemu_test(
            NAME gui.notepad_exit
            SUITE gui.close
            DIRECT
            APP "${FOREVER95_NOTEPAD_EXE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/notepad_exit.script"
            TIMEOUT 30
            LABELS "gui;input;notepad"
            EXPECT
                "INPUT_READY:"
                "CHECK: close_program_exited PASS"
                "CHECK: close_no_window_left PASS"
                "APP_EXIT: 0"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT ${FOREVER95_W95T_REJECT})

        # Notepad as a person leaves it: a line, Enter, the time and date.
        # The frame was looked at before it was pinned.
        set(FOREVER95_SCENE_NOTEPAD_FINAL_SHA256
            "d9a149ae03b8054b8467c6fba0b0a2722ec478d35870ceee8691134afbfc1559")
        set(notepad_final "GUI_CHILD_TEXT: id=0000000F text=Notes~^1:05 PM 10/31/26")

        forever95_add_qemu_test(
            NAME gui.notepad_final
            SUITE gui.notepad_final
            DIRECT
            APP "${FOREVER95_NOTEPAD_EXE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/notepad_final.script"
            RTC 2026-10-31T13:05:09
            TIMEOUT 30
            LABELS "gui;input;notepad"
            EXPECT
                "INPUT_READY:"
                "GUI_TOP_WINDOW: title=Untitled - Notepad"
                "${notepad_final}"
                "GUI_FRAME_HASH: scene=notepad_final fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_NOTEPAD_FINAL_SHA256}"
                "CHECK: click_program_exited PASS"
                "APP_EXIT: 0"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT ${FOREVER95_W95T_REJECT})
        forever95_add_qemu_test(
            NAME gui.notepad_final_screendump
            APP "${FOREVER95_NOTEPAD_EXE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/notepad_final.script"
            SCREENDUMP "${FOREVER95_SCENE_NOTEPAD_FINAL_SHA256}"
            RTC 2026-10-31T13:05:09
            TIMEOUT 30
            LABELS "gui;gfx;input;notepad"
            EXPECT
                "GUI: desktop multiboot-fb"
                "${notepad_final}"
                "GUI_FRAME_READY: scene=notepad_final"
                "APP_EXIT: 0"
            REJECT ${FOREVER95_W95T_REJECT})

        # The clipboard between two programs: Notepad, then the Calculator
        # over its corner; 42 copied in the Calculator and pasted in Notepad,
        # as the Calculator copies it: its display without the decimal point.
        if(EXISTS "${FOREVER95_CALC_EXE}")
            forever95_add_qemu_test(
                NAME gui.notepad_calc
                SUITE gui.notepad_calc
                DIRECT
                APP "${FOREVER95_NOTEPAD_EXE}"
                NEXT_APP "${FOREVER95_CALC_EXE}"
                INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/notepad_calc.script"
                TIMEOUT 30
                LABELS "gui;input;notepad;calc"
                EXPECT
                    "INPUT_READY:"
                    "GUI_TOP_WINDOW: title=Untitled - Notepad"
                    "GUI_CHILD_TEXT: id=0000000F text= 42"
                    "CHECK: pair_exited PASS"
                    "CHECK: gui_released PASS"
                    "TEST_RESULT: PASS"
                REJECT ${FOREVER95_W95T_REJECT})
        endif()

        # Two lines typed, the second after a tab, a word taken back with
        # Backspace, more typed where the arrows, End and Ctrl+End put the
        # caret, and the last word copied with Notepad's Ctrl+C and pasted
        # after itself: the box's text shows its CR, LF and tab as ~, ^ and >.
        # The frame was looked at before it was pinned.
        set(FOREVER95_SCENE_NOTEPAD_TYPE_SHA256
            "f7acd40c8bd3ce49aa24ae8bc5d6e670957fcba88bea71c2dd5713b7a888917d")
        set(notepad_typed "GUI_CHILD_TEXT: id=0000000F text=Hello!~^>world~^okok")

        forever95_add_qemu_test(
            NAME gui.notepad_type
            SUITE gui.notepad_type
            DIRECT
            APP "${FOREVER95_NOTEPAD_EXE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/notepad_type.script"
            TIMEOUT 30
            LABELS "gui;input;notepad"
            EXPECT
                "INPUT_READY:"
                "GUI_TOP_WINDOW: title=Untitled - Notepad"
                "${notepad_typed}"
                "GUI_FRAME_HASH: scene=notepad_type fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_NOTEPAD_TYPE_SHA256}"
                "CHECK: click_program_exited PASS"
                "APP_EXIT: 0"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT ${FOREVER95_W95T_REJECT})
        forever95_add_qemu_test(
            NAME gui.notepad_type_screendump
            APP "${FOREVER95_NOTEPAD_EXE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/notepad_type.script"
            SCREENDUMP "${FOREVER95_SCENE_NOTEPAD_TYPE_SHA256}"
            TIMEOUT 30
            LABELS "gui;gfx;input;notepad"
            EXPECT
                "GUI: desktop multiboot-fb"
                "${notepad_typed}"
                "GUI_FRAME_READY: scene=notepad_type"
                "APP_EXIT: 0"
            REJECT ${FOREVER95_W95T_REJECT})

        # A line too long for the box, which scrolls along as it is typed, then
        # Edit > Word Wrap, for which Notepad makes its box anew with the style
        # that wraps and hands it the text, the caret at its start. The frame
        # was looked at before it was pinned.
        set(FOREVER95_SCENE_NOTEPAD_WRAP_SHA256
            "96b7eedc3e439d8f377c0efc3053ffc0ada61e177e572682163e8b1b9a50f098")
        set(notepad_wrapped "GUI_CHILD_TEXT: id=0000000F text=the quick brown fox jumps over the lazy dog the quick brown fox jumps over the lazy dog ")

        forever95_add_qemu_test(
            NAME gui.notepad_wrap
            SUITE gui.notepad_wrap
            DIRECT
            APP "${FOREVER95_NOTEPAD_EXE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/notepad_wrap.script"
            TIMEOUT 30
            LABELS "gui;input;notepad"
            EXPECT
                "INPUT_READY:"
                "GUI_TOP_WINDOW: title=Untitled - Notepad"
                "${notepad_wrapped}"
                "GUI_FRAME_HASH: scene=notepad_wrap fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_NOTEPAD_WRAP_SHA256}"
                "CHECK: click_program_exited PASS"
                "APP_EXIT: 0"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT ${FOREVER95_W95T_REJECT})
        forever95_add_qemu_test(
            NAME gui.notepad_wrap_screendump
            APP "${FOREVER95_NOTEPAD_EXE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/notepad_wrap.script"
            SCREENDUMP "${FOREVER95_SCENE_NOTEPAD_WRAP_SHA256}"
            TIMEOUT 30
            LABELS "gui;gfx;input;notepad"
            EXPECT
                "GUI: desktop multiboot-fb"
                "${notepad_wrapped}"
                "GUI_FRAME_READY: scene=notepad_wrap"
                "APP_EXIT: 0"
            REJECT ${FOREVER95_W95T_REJECT})

        # 24 lines typed, more than the box's 18 show, then the box's own bar
        # clicked and dragged: three lines up, a page up, and the thumb 40
        # pixels down, which is line 4 of 25. The bar's line says so, and the
        # frame was looked at before it was pinned.
        set(FOREVER95_SCENE_NOTEPAD_SCROLL_SHA256
            "4cf52b23f7d4326ae54a1eafe67ba8bb81ef7476d0fcf763284e6102b939173f")
        set(notepad_scrolled "GUI_CHILD_SCROLL: id=0000000F v=0,24,18,4 h=0,8,9,0")
        forever95_add_qemu_test(
            NAME gui.notepad_scroll
            DIRECT
            APP "${FOREVER95_NOTEPAD_EXE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/notepad_scroll.script"
            TIMEOUT 30
            LABELS "gui;input;notepad"
            EXPECT
                "INPUT_READY:"
                "GUI_TOP_WINDOW: title=Untitled - Notepad"
                "${notepad_scrolled}"
                "GUI_FRAME_HASH: scene=notepad_scroll fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_NOTEPAD_SCROLL_SHA256}"
                "CHECK: click_program_exited PASS"
                "APP_EXIT: 0"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT ${FOREVER95_W95T_REJECT})
        forever95_add_qemu_test(
            NAME gui.notepad_scroll_screendump
            APP "${FOREVER95_NOTEPAD_EXE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/notepad_scroll.script"
            SCREENDUMP "${FOREVER95_SCENE_NOTEPAD_SCROLL_SHA256}"
            TIMEOUT 30
            LABELS "gui;gfx;input;notepad"
            EXPECT
                "GUI: desktop multiboot-fb"
                "${notepad_scrolled}"
                "GUI_FRAME_READY: scene=notepad_scroll"
                "APP_EXIT: 0"
            REJECT ${FOREVER95_W95T_REJECT})
    endif()

    # Windows 95's TASKMAN.EXE beside a program's windows, with Windows 95's
    # COMCTL32 (local copies only, each held to its bytes): listed, asked their
    # icons from TASKMAN's thread, cascaded, minimized and one switched to;
    # its Run and Shut Down boxes opened and cancelled; and its settings kept
    # in the registry at its end.
    forever95_local_binary(taskman_test_exe "apps/TASKMAN.EXE"
        "3bd6d97b7df988e52fccc0e66cabeb16b6c84cbbe1bcf6fd935ca0109d926b63")
    if(taskman_test_exe AND gallery_comctl32)
        forever95_build_pe_fixture(
            NAME app_gui_taskman
            SOURCE app_gui_taskman.c
            DEF kernel32_gui_taskman.def
            LIBRARIES user32_gui_taskman.def advapi32_gui_taskman.def
            PROFILE minimal
            GUI
            OUT_VARIABLE gui_taskman_fixture)

        forever95_add_qemu_test(
            NAME gui.taskman
            APP "${gui_taskman_fixture}"
            LIBRARIES "${taskman_test_exe}" "${gallery_comctl32}"
            LABELS "gui;taskman;comctl32"
            TIMEOUT 60
            EXPECT
                "TEST_BEGIN: gui.taskman"
                "CHECK: taskman_started PASS"
                "CHECK: taskman_listed PASS"
                "CHECK: taskman_cascaded PASS"
                "CHECK: taskman_minimized PASS"
                "CHECK: taskman_switched PASS"
                "CHECK: taskman_boxes PASS"
                "CHECK: taskman_kept PASS"
                "CHECK: space_destroyed PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")
    endif()

    # Windows 95's Paint and MFC 3.0's DLLs (local copies only, each held to
    # its bytes), in the folders Windows 95 keeps them in, with our OLE DLLs,
    # WINSPOOL.DRV and COMDLG32.DLL beside MFC's (ADR-251).
    forever95_local_binary(mspaint_exe "apps/MSPAINT.EXE"
        "86fc83f836b745566df3c509b7210f1201e2b6bb2e09367260e7cdc800186d55")
    forever95_local_binary(mfc30_dll "sys/MFC30.DLL"
        "4adcdda8035a13b8a942c8d6d65709707e1c36033006c25b7352ff0f9cbe9d82")
    forever95_local_binary(mfco30_dll "sys/MFCO30.DLL"
        "51f197a23106b3ebac9c3f1d08336dde95b1280ee571b412338fc5efdffe99ed")
    forever95_local_binary(mfcans32_dll "sys/MFCANS32.DLL"
        "5f996964faa7fa750b07f32c11f40546a2d9130d82cdfcb3b3d5455017b88685")
    forever95_local_binary(mfcuia32_dll "sys/MFCUIA32.DLL"
        "8a6ba8b4eb27f3f4072ce8b98718597700c8843921886a0d18e4746ed1f5e37d")
    forever95_local_binary(mspaint_msvcrt20 "sys/MSVCRT20.DLL"
        "4b3b86420b99341d00b2e55c6273f54e40595978c0c671c8d2f9430a075634ee")
    # The MFC programs get Windows 95's OLEDLG.DLL as it is; ours stays built and
    # tested, the one to grow into its replacement (ADR-256).
    if(FOREVER95_OWN_OLEDLG)
        set(mfc_oledlg "${FOREVER95_OLEDLG_LIBRARY}")
    else()
        forever95_local_binary(mfc_oledlg "sys/OLEDLG.DLL"
            "df573d03764e85f4ebc138e26599b7619eeb7515b8f05ef4ff4a630257632ef4")
    endif()
    set(mspaint_ready FALSE)
    if(mspaint_exe AND mfc30_dll AND mfco30_dll AND mfcans32_dll AND mfcuia32_dll AND
       mspaint_msvcrt20 AND mfc_oledlg)
        set(mspaint_ready TRUE)
        # What Paint loads from C:\WINDOWS\SYSTEM, COMDLG32.DLL apart: every GUI
        # boot carries that one as the built-in library (ADR-252).
        set(mspaint_libraries
            "${mfc30_dll}" "${mfco30_dll}" "${mfcans32_dll}" "${mfcuia32_dll}"
            "${mspaint_msvcrt20}" "${FOREVER95_OLE32_LIBRARY}" "${FOREVER95_OLEAUT32_LIBRARY}"
            "${mfc_oledlg}" "${FOREVER95_WINSPOOL_LIBRARY}")
        set(mspaint_system_files ${mspaint_libraries} "${FOREVER95_COMDLG32_LIBRARY}")
    endif()

    # Windows 95's WordPad over its own RICHED32.DLL and Paint's DLLs (ADR-256).
    forever95_local_binary(wordpad_exe "apps/WORDPAD.EXE"
        "75d4bf611b107df98b7ee3d15755e0b5baa10534fb5e2ac2babed05c608193ea")
    forever95_local_binary(riched32_dll "sys/RICHED32.DLL"
        "73d1bc415994d52c0b0f6f98f7571ac83a624b466093f730fdd80ef2020819bd")
    set(wordpad_ready FALSE)
    if(mspaint_ready AND wordpad_exe AND riched32_dll)
        set(wordpad_ready TRUE)
        set(wordpad_libraries ${mspaint_libraries} "${riched32_dll}")
        set(wordpad_system_files ${wordpad_libraries} "${FOREVER95_COMDLG32_LIBRARY}")
    endif()

    # Windows 95's Paint over MFC 3.0's DLLs and our OLE DLLs, every one a
    # module, as GALLERY's image carries COMCTL32 (local copies only).
    if(mspaint_ready)
        forever95_add_hand_image(
            NAME hand.mspaint
            APP "${mspaint_exe}"
            LIBRARIES ${mspaint_libraries}
            INIT)
    endif()

    # Windows 95's WordPad, its DLLs modules as Paint's are (local copies only).
    if(wordpad_ready)
        forever95_add_hand_image(
            NAME hand.wordpad
            APP "${wordpad_exe}"
            LIBRARIES ${wordpad_libraries}
            INIT)
    endif()

    # SHELL.EXE as the shell of an image that carries every program the
    # others carry one at a time (ADR-186), so that they can be tried
    # together, each in a folder of its C: as Windows 95 keeps them, and
    # started from there (ADR-200): CALC and Notepad in C:\WINDOWS,
    # COMCTL32.DLL in its SYSTEM, the games with their DLLs in C:\GAMES, and
    # GALLERY in C:\GALLERY. Its Start menu shows those this tree has through
    # shortcuts in C:\WINDOWS\Start Menu, as Windows 95 keeps them (ADR-221).
    # The other images keep their one program as a module, and no shell.
    set(shell_dir "${CMAKE_CURRENT_BINARY_DIR}/hand_shell")
    file(MAKE_DIRECTORY "${shell_dir}")
    # The Start menu's folders and shortcuts, as Windows 95's Start Menu holds
    # them (SHOTSS: Programs = Accessories, StartUp, Gallery; Accessories =
    # Games, Calculator, Notepad), each shortcut made after its program.
    set(programs_folder "WINDOWS\\Start Menu\\Programs")
    string(CONCAT shell_links "dir \"WINDOWS\\Start Menu\"\n"
        "dir \"${programs_folder}\"\n"
        "dir \"${programs_folder}\\Accessories\"\n"
        "dir \"${programs_folder}\\Accessories\\Games\"\n"
        "dir \"${programs_folder}\\StartUp\"\n"
        "dir \"WINDOWS\\Recent\"\n"
        "dir \"WINDOWS\\Desktop\"\n")
    set(shell_disk_entries "")
    set(shell_disk_files "")
    if(EXISTS "${FOREVER95_CALC_EXE}")
        string(APPEND shell_links
            "link \"${programs_folder}\\Accessories\\Calculator.lnk\" WINDOWS\\CALC.EXE\n")
        string(APPEND shell_disk_entries "file WINDOWS\\CALC.EXE ${FOREVER95_CALC_EXE}\n")
        list(APPEND shell_disk_files "${FOREVER95_CALC_EXE}")
    endif()
    if(EXISTS "${FOREVER95_NOTEPAD_EXE}")
        string(APPEND shell_links
            "link \"${programs_folder}\\Accessories\\Notepad.lnk\" WINDOWS\\NOTEPAD.EXE\n")
        string(APPEND shell_disk_entries "file WINDOWS\\NOTEPAD.EXE ${FOREVER95_NOTEPAD_EXE}\n")
        list(APPEND shell_disk_files "${FOREVER95_NOTEPAD_EXE}")
    endif()
    if(games_libraries)
        string(APPEND shell_disk_entries "dir GAMES\n")
        foreach(game_entry IN ITEMS "FreeCell=FREECELL" "Minesweeper=WINMINE" "Solitaire=SOL")
            string(REPLACE "=" ";" game_parts "${game_entry}")
            list(GET game_parts 0 game_title)
            list(GET game_parts 1 game)
            if(EXISTS "${FOREVER95_NT4_DIR}/${game}.EXE")
                string(APPEND shell_links "link \"${programs_folder}\\Accessories\\Games\\"
                    "${game_title}.lnk\" GAMES\\${game}.EXE\n")
                string(APPEND shell_disk_entries
                    "file GAMES\\${game}.EXE ${FOREVER95_NT4_DIR}/${game}.EXE\n")
                list(APPEND shell_disk_files "${FOREVER95_NT4_DIR}/${game}.EXE")
            endif()
        endforeach()
        foreach(library IN LISTS games_libraries)
            get_filename_component(library_name "${library}" NAME)
            string(TOUPPER "${library_name}" library_name)
            string(APPEND shell_disk_entries "file GAMES\\${library_name} ${library}\n")
            list(APPEND shell_disk_files "${library}")
        endforeach()
    endif()
    # Paint in C:\Program Files\Accessories as Windows 95 installs it, its
    # shortcut beside Calculator's and Notepad's, MFC's DLLs and ours in SYSTEM.
    if(mspaint_ready)
        string(APPEND shell_links "link \"${programs_folder}\\Accessories\\Paint.lnk\" "
            "\"Program Files\\Accessories\\MSPAINT.EXE\"\n")
        string(APPEND shell_disk_entries "dir \"Program Files\"\n"
            "dir \"Program Files\\Accessories\"\n"
            "file \"Program Files\\Accessories\\MSPAINT.EXE\" ${mspaint_exe}\n")
        list(APPEND shell_disk_files "${mspaint_exe}")
        foreach(library IN LISTS mspaint_libraries)
            get_filename_component(library_name "${library}" NAME)
            string(TOUPPER "${library_name}" library_name)
            string(APPEND shell_disk_entries "file WINDOWS\\SYSTEM\\${library_name} ${library}\n")
            list(APPEND shell_disk_files "${library}")
        endforeach()
    endif()
    # WordPad beside Paint, its shortcut with theirs, RICHED32.DLL in SYSTEM.
    if(wordpad_ready)
        string(APPEND shell_links "link \"${programs_folder}\\Accessories\\WordPad.lnk\" "
            "\"Program Files\\Accessories\\WORDPAD.EXE\"\n")
        string(APPEND shell_disk_entries
            "file \"Program Files\\Accessories\\WORDPAD.EXE\" ${wordpad_exe}\n"
            "file WINDOWS\\SYSTEM\\RICHED32.DLL ${riched32_dll}\n")
        list(APPEND shell_disk_files "${wordpad_exe}" "${riched32_dll}")
    endif()
    # Windows 95's WRITE.EXE in C:\\WINDOWS, which hands a Write file to
    # WordPad through App Paths, and the Write converter beside WORDPAD.EXE,
    # where WordPad looks for it by its bare name, with the VERSION.DLL it
    # imports.
    forever95_local_binary(write_exe "apps/WRITE.EXE"
        "760ae344e6f63ca2efde3fb6151d127003fbe0819e85fed0b218d8c813463aa2")
    forever95_local_binary(write_converter "wordpad-survey/WRITE32.WPC"
        "564345bc94f6e3e7868cbc87b12a4e6f81c5fbf774f4948d1569b3811331bbf6")
    set(write_ready FALSE)
    if(wordpad_ready AND write_exe AND write_converter)
        set(write_ready TRUE)
        string(APPEND shell_disk_entries
            "file WINDOWS\\WRITE.EXE ${write_exe}\n"
            "file \"Program Files\\Accessories\\WRITE32.WPC\" ${write_converter}\n"
            "file WINDOWS\\SYSTEM\\VERSION.DLL ${FOREVER95_VERSION_LIBRARY}\n")
        list(APPEND shell_disk_files "${write_exe}" "${write_converter}"
            "${FOREVER95_VERSION_LIBRARY}")
    endif()
    if(gallery_comctl32)
        string(APPEND shell_links
            "link \"${programs_folder}\\Gallery.lnk\" GALLERY\\GALLERY.EXE\n")
        string(APPEND shell_disk_entries
            "file WINDOWS\\SYSTEM\\COMCTL32.DLL ${gallery_comctl32}\n"
            "dir GALLERY\n"
            "file GALLERY\\GALLERY.EXE ${gallery_exe}\n")
        list(APPEND shell_disk_files "${gallery_comctl32}" "${gallery_exe}")
    endif()
    # Windows 95's Task Manager, in C:\WINDOWS as there, with the COMCTL32 it
    # imports in its SYSTEM.
    forever95_local_binary(taskman_exe "apps/TASKMAN.EXE"
        "3bd6d97b7df988e52fccc0e66cabeb16b6c84cbbe1bcf6fd935ca0109d926b63")
    if(taskman_exe AND gallery_comctl32)
        string(APPEND shell_disk_entries "file WINDOWS\\TASKMAN.EXE ${taskman_exe}\n")
        list(APPEND shell_disk_files "${taskman_exe}")
    endif()
    # Windows 95's Registry Editor, in C:\WINDOWS as there, where Start >
    # Run finds "regedit" by its bare name, with the COMCTL32 it imports.
    set(regedit_sha256 "a8411f1d924e7535ae4fffe7aec05947439c0c64653044e03131f29a3e666ade")
    forever95_local_binary(regedit_exe "apps/REGEDIT.EXE" "${regedit_sha256}")
    if(regedit_exe AND gallery_comctl32)
        string(APPEND shell_disk_entries "file WINDOWS\\REGEDIT.EXE ${regedit_exe}\n")
        list(APPEND shell_disk_files "${regedit_exe}")
    endif()
    # WinRAR 2.00's installer, in C:\SETUP, which installs WinRAR into
    # C:\WinRAR; WinRAR itself is started from Files there until the shell
    # answers Program Manager's DDE and makes the group the installer asks for.
    forever95_local_binary(winrar_setup "apps/archivers/dl/winrar200.exe"
        "aa265efd40fe8ebfa74aa9fa216d1de759acb959948ceb25326f5ab33f3ccc99")
    # Acrobat Reader 3.01's self-extractor beside it, whose 16-bit installer
    # runs to its own error box (ADR-283; its engine is G5's).
    forever95_local_binary(acrobat_setup "misc-windows-programs/dl/acrobat3.exe"
        "2f68e82de117a3d0d81baab111fc56213a61c230416a2c5d33143f1eea4c5ea3")
    if(winrar_setup OR acrobat_setup)
        string(APPEND shell_disk_entries "dir SETUP\n")
    endif()
    if(winrar_setup)
        string(APPEND shell_disk_entries "file SETUP\\WINRAR20.EXE ${winrar_setup}\n")
        list(APPEND shell_disk_files "${winrar_setup}")
    endif()
    if(acrobat_setup)
        string(APPEND shell_disk_entries "file SETUP\\ACROBAT3.EXE ${acrobat_setup}\n")
        list(APPEND shell_disk_files "${acrobat_setup}")
        # The DLLs Acrobat's installer imports that Windows 95 keeps in SYSTEM,
        # whether Paint brought them or not.
        string(APPEND shell_disk_entries
            "file WINDOWS\\SYSTEM\\VERSION.DLL ${FOREVER95_VERSION_LIBRARY}\n"
            "file WINDOWS\\SYSTEM\\OLE32.DLL ${FOREVER95_OLE32_LIBRARY}\n"
            "file WINDOWS\\SYSTEM\\WINSPOOL.DRV ${FOREVER95_WINSPOOL_LIBRARY}\n")
        list(APPEND shell_disk_files "${FOREVER95_VERSION_LIBRARY}" "${FOREVER95_OLE32_LIBRARY}"
            "${FOREVER95_WINSPOOL_LIBRARY}")
    endif()
    # COMDLG32.DLL in its SYSTEM, as Windows 95 keeps it: the drive's copy is
    # the one a program loads (ADR-200), before the boot's built-in.
    string(APPEND shell_disk_entries
        "file WINDOWS\\SYSTEM\\COMDLG32.DLL ${FOREVER95_COMDLG32_LIBRARY}\n")
    list(APPEND shell_disk_files "${FOREVER95_COMDLG32_LIBRARY}")
    # The DOS host in C:\WINDOWS\SYSTEM, where Windows 95 keeps its own DOS
    # support, and the DOS hello programs in C:\DOS (ADR-273).
    string(APPEND shell_disk_entries
        "file WINDOWS\\SYSTEM\\DOSHOST.EXE ${FOREVER95_DOSHOST_PROGRAM}\n"
        "dir DOS\n"
        "file DOS\\HELLO.COM ${FOREVER95_DOS_DIR}/HELLO.COM\n"
        "file DOS\\HELLO.EXE ${FOREVER95_DOS_DIR}/HELLO.EXE\n")
    list(APPEND shell_disk_files "${FOREVER95_DOSHOST_PROGRAM}" "${FOREVER95_DOS_DIR}/HELLO.COM"
        "${FOREVER95_DOS_DIR}/HELLO.EXE")
    # The Win16 host beside it, and in C:\WIN16 to run from the Run box a
    # 16-bit "Hello, world!" box (ADR-278) and a 16-bit window program with its
    # menu, painting, clock and About box (ADR-283).
    if(FOREVER95_CAN_BUILD_NE_FIXTURES)
        string(APPEND shell_disk_entries
            "file WINDOWS\\SYSTEM\\W16HOST.EXE ${FOREVER95_W16HOST_PROGRAM}\n"
            "dir WIN16\n"
            "file WIN16\\HELLO.EXE ${w16_hello_program}\n"
            "file WIN16\\DEMO.EXE ${w16_demo_program}\n")
        list(APPEND shell_disk_files "${FOREVER95_W16HOST_PROGRAM}" "${w16_hello_program}"
            "${w16_demo_program}")
    endif()
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/disks/hand_readme.txt"
        "${shell_dir}/hand_readme.txt" COPYONLY)
    file(WRITE "${shell_dir}/disk.txt"
        "# hand.shell's C:: the hand images' README.TXT and C:\\WINDOWS, the\n"
        "# image's programs in their folders, and the Start Menu's shortcuts to them.\n"
        "file README.TXT hand_readme.txt\n"
        "dir WINDOWS\n"
        "dir WINDOWS\\SYSTEM\n"
        "dir WINDOWS\\TEMP\n"
        "${shell_disk_entries}"
        "${shell_links}")
    forever95_build_disk(
        NAME hand_shell
        IDE
        MANIFEST "${shell_dir}/disk.txt"
        FILES "${shell_dir}/hand_readme.txt" ${shell_disk_files}
        OUT_VARIABLE hand_shell_disk)
    forever95_add_hand_image(
        NAME hand.shell
        APP "${FOREVER95_SHELL_PROGRAM}"
        DISK hand_shell
        INIT)

    # Acrobat Reader 3.01's installer from hand.shell's Run box, its boxes held
    # to Windows 95's W1 shots (local, the assets build only), on a copy of the
    # image's IDE disk: the install writes more than the RAM disk keeps.
    if(FOREVER95_WIN95_FONTS AND acrobat_setup AND wordpad_ready AND write_exe AND
       write_converter)
        forever95_add_shots_test(NAME acrobat IMAGE hand.shell DRIVE TIMEOUT 420
            SHOTS "${FOREVER95_SHOTS_DIR}/w16-w1")
    endif()

    # Windows 95's REGEDIT.EXE from C:\WINDOWS with its COMCTL32 (local
    # copies only, each held to its bytes), worked as a user works it:
    # HKEY_CURRENT_USER opened, a string value made, named and given its
    # data, the branch exported to C:\X.REG and imported back through our
    # COMDLG32, Connect and Print refused, and the value kept at its end.
    if(regedit_exe AND gallery_comctl32)
        forever95_build_pe_fixture(
            NAME app_gui_regedit
            SOURCE app_gui_regedit.c
            DEF kernel32_gui_regedit.def
            LIBRARIES user32_gui_regedit.def advapi32_gui_regedit.def
            PROFILE minimal
            GUI
            OUT_VARIABLE gui_regedit_fixture)
        file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/disks/regedit.txt"
            CONTENT "dir WINDOWS\ndir WINDOWS\\SYSTEM\nfile WINDOWS\\REGEDIT.EXE @regedit_exe@\nfile WINDOWS\\SYSTEM\\COMCTL32.DLL @gallery_comctl32@\n"
            @ONLY)
        forever95_build_disk(
            NAME regedit
            MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/disks/regedit.txt"
            FILES "${regedit_exe}" "${gallery_comctl32}"
            OUT_VARIABLE regedit_disk)
        forever95_add_qemu_test(
            NAME gui.regedit
            APP "${gui_regedit_fixture}"
            SYSTEM c_drive
            LIBRARIES "${regedit_disk}"
            TIMEOUT 120
            LABELS "gui;comctl32;local;component"
            EXPECT
                "TEST_BEGIN: gui.regedit"
                "COMPONENT: fat ready"
                "CHECK: volume_offered PASS"
                "LOADED: C:\\WINDOWS\\REGEDIT.EXE"
                "LOADED: C:\\WINDOWS\\SYSTEM\\COMCTL32.DLL"
                "CHECK: regedit_started PASS"
                "CHECK: regedit_opened PASS"
                "CHECK: regedit_made PASS"
                "CHECK: regedit_modified PASS"
                "CHECK: regedit_exported PASS"
                "CHECK: regedit_imported PASS"
                "CHECK: regedit_connect PASS"
                "CHECK: regedit_print PASS"
                "CHECK: regedit_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")
    endif()

    if(mspaint_ready)
        string(CONCAT mspaint_disk_entries
            "dir \"Program Files\"\n"
            "dir \"Program Files\\Accessories\"\n"
            "file \"Program Files\\Accessories\\MSPAINT.EXE\" ${mspaint_exe}\n"
            "dir WINDOWS\ndir WINDOWS\\SYSTEM\ndir WINDOWS\\TEMP\n")
        foreach(system_file IN LISTS mspaint_system_files)
            get_filename_component(system_name "${system_file}" NAME)
            string(TOUPPER "${system_name}" system_name)
            string(APPEND mspaint_disk_entries
                "file WINDOWS\\SYSTEM\\${system_name} ${system_file}\n")
        endforeach()
        file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/disks/mspaint.txt" "${mspaint_disk_entries}")
        forever95_build_disk(
            NAME mspaint
            MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/disks/mspaint.txt"
            FILES "${mspaint_exe}" ${mspaint_system_files}
            OUT_VARIABLE mspaint_disk)
        # Run 12's Paint modes' disks (ADR-259): copy B's, with Paint in its folder
        # and its DLLs where the guest had them, Windows Messaging as far as MFC
        # looks for it to keep File's Send... ([MAIL] MAPI=1 and a MAPI32.DLL on the
        # path; nothing loads it) and the Recent folder every Windows 95 has, where
        # the boxes put their documents' shortcuts; the shell's folders too for the
        # one that ran under Explorer.
        set(w95t_mail_entries
            "bytes WINDOWS\\WIN.INI 5B4D41494C5D0D0A4D4150493D310D0A\n"
            "fill WINDOWS\\SYSTEM\\MAPI32.DLL 0 zero\n"
            "dir WINDOWS\\Recent\n")
        foreach(base IN ITEMS copyb shell)
            file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/disks/w95t_paint_${base}.txt"
                "include ${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t_${base}.txt\n"
                "${mspaint_disk_entries}" ${w95t_mail_entries})
            forever95_build_disk(
                NAME w95t_paint_${base}
                MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/disks/w95t_paint_${base}.txt"
                FILES "${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t_${base}.txt"
                      "${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t_copyb.txt"
                      "${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t.txt"
                      "${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t_rev.txt"
                      "${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t_shell_folders.txt"
                      "${mspaint_exe}" ${mspaint_system_files}
                OUT_VARIABLE w95t_paint_${base}_disk)
        endforeach()

        # Paint from its folder on C:, its frame up with an untitled picture,
        # then closed, its process ending with 0.
        forever95_build_pe_fixture(
            NAME app_gui_mspaint
            SOURCE app_gui_mspaint.c
            DEF kernel32_gui_mspaint.def
            LIBRARIES user32_gui_mspaint.def
            PROFILE minimal
            GUI
            OUT_VARIABLE gui_mspaint_fixture)
        forever95_add_qemu_test(
            NAME gui.mspaint_start
            APP "${gui_mspaint_fixture}"
            SYSTEM c_drive
            LIBRARIES "${mspaint_disk}"
            TIMEOUT 240
            LABELS "gui;mspaint;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.mspaint_start"
                "COMPONENT: fat ready"
                "CHECK: volume_offered PASS"
                "LOADED: C:\\PROGRAM FILES\\ACCESSORIES\\MSPAINT.EXE"
                "LOADED: C:\\WINDOWS\\SYSTEM\\MFC30.DLL"
                "LOADED: C:\\WINDOWS\\SYSTEM\\OLE32.DLL"
                "CHECK: mspaint_started PASS"
                "CHECK: mspaint_untitled PASS"
                "CHECK: mspaint_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")

        # Paint used with the mouse, its menus and its boxes, each role's
        # results read back from the pictures it saves on C: (ADR-251).
        forever95_build_pe_fixture(
            NAME app_gui_mspaint_use
            SOURCE app_gui_mspaint_use.c
            DEF kernel32_gui_mspaint_use.def
            LIBRARIES user32_gui_mspaint_use.def gdi32_gui_mspaint_use.def
                      advapi32_gui_mspaint_use.def
            PROFILE minimal
            GUI
            OUT_VARIABLE gui_mspaint_use_fixture)
        forever95_add_qemu_test(
            NAME gui.mspaint_tools
            APP "${gui_mspaint_use_fixture}"
            ARGS "/tools"
            SYSTEM c_drive
            LIBRARIES "${mspaint_disk}"
            TIMEOUT 300
            LABELS "gui;mspaint;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.mspaint_tools"
                "CHECK: mspaint_started PASS"
                "CHECK: tools_saved PASS"
                "CHECK: tools_pencil PASS"
                "CHECK: tools_line PASS"
                "CHECK: tools_rectangle PASS"
                "CHECK: tools_ellipse PASS"
                "CHECK: tools_fill PASS"
                "CHECK: tools_fill_around PASS"
                "CHECK: mspaint_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")
        forever95_add_qemu_test(
            NAME gui.mspaint_files
            APP "${gui_mspaint_use_fixture}"
            ARGS "/files"
            SYSTEM c_drive
            LIBRARIES "${mspaint_disk}"
            TIMEOUT 300
            LABELS "gui;mspaint;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.mspaint_files"
                "CHECK: mspaint_started PASS"
                "CHECK: files_saved PASS"
                "CHECK: files_new PASS"
                "CHECK: files_opened PASS"
                "CHECK: files_resaved PASS"
                "CHECK: mspaint_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")
        forever95_add_qemu_test(
            NAME gui.mspaint_edit
            APP "${gui_mspaint_use_fixture}"
            ARGS "/edit"
            SYSTEM c_drive
            LIBRARIES "${mspaint_disk}"
            TIMEOUT 300
            LABELS "gui;mspaint;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.mspaint_edit"
                "CHECK: mspaint_started PASS"
                "CHECK: edit_copied PASS"
                "CHECK: edit_pasted PASS"
                "CHECK: edit_undone PASS"
                "CHECK: edit_inverted PASS"
                "CHECK: edit_flipped PASS"
                "CHECK: edit_stretched PASS"
                "CHECK: edit_attributes PASS"
                "CHECK: edit_colors PASS"
                "CHECK: edit_zoomed PASS"
                "CHECK: edit_undone_saved PASS"
                "CHECK: mspaint_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")
        forever95_add_qemu_test(
            NAME gui.mspaint_formats
            APP "${gui_mspaint_use_fixture}"
            ARGS "/formats"
            SYSTEM c_drive
            LIBRARIES "${mspaint_disk}"
            TIMEOUT 300
            LABELS "gui;mspaint;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.mspaint_formats"
                "CHECK: mspaint_started PASS"
                "CHECK: formats_24 PASS"
                "CHECK: formats_256 PASS"
                "CHECK: formats_16 PASS"
                "CHECK: formats_mono PASS"
                "CHECK: formats_kept PASS"
                "CHECK: formats_opened PASS"
                "CHECK: formats_palette PASS"
                "CHECK: mspaint_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")
        forever95_add_qemu_test(
            NAME gui.mspaint_view
            APP "${gui_mspaint_use_fixture}"
            ARGS "/view"
            SYSTEM c_drive
            LIBRARIES "${mspaint_disk}"
            TIMEOUT 300
            LABELS "gui;mspaint;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.mspaint_view"
                "CHECK: mspaint_started PASS"
                "CHECK: view_colors PASS"
                "CHECK: view_bars PASS"
                "CHECK: view_thumbnail PASS"
                "CHECK: view_bitmap PASS"
                "CHECK: view_zoom PASS"
                "CHECK: mspaint_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")
        # A 1024x768 picture copied whole (ADR-249's amendment): the clipboard
        # takes its DIB in frames of its own, and the heap the OLE stream Paint
        # grows past a megabyte. With 64 MB Paint runs short before then: every
        # bitmap keeps a 32-bit picture beside Paint's section.
        forever95_add_qemu_test(
            NAME gui.mspaint_big
            APP "${gui_mspaint_use_fixture}"
            ARGS "/big"
            SYSTEM c_drive
            LIBRARIES "${mspaint_disk}"
            MEMORY 128
            TIMEOUT 300
            LABELS "gui;mspaint;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.mspaint_big"
                "CHECK: mspaint_started PASS"
                "CHECK: big_copied PASS"
                "CHECK: mspaint_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")
        forever95_add_qemu_test(
            NAME gui.mspaint_spray
            APP "${gui_mspaint_use_fixture}"
            ARGS "/spray"
            SYSTEM c_drive
            LIBRARIES "${mspaint_disk}"
            TIMEOUT 300
            LABELS "gui;mspaint;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.mspaint_spray"
                "CHECK: mspaint_started PASS"
                "CHECK: spray_airbrush PASS"
                "CHECK: spray_erased PASS"
                "CHECK: spray_color_erased PASS"
                "CHECK: spray_picked PASS"
                "CHECK: mspaint_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")
        forever95_add_qemu_test(
            NAME gui.mspaint_text
            APP "${gui_mspaint_use_fixture}"
            ARGS "/text"
            SYSTEM c_drive
            LIBRARIES "${mspaint_disk}"
            TIMEOUT 300
            LABELS "gui;mspaint;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.mspaint_text"
                "CHECK: mspaint_started PASS"
                "CHECK: text_fonts PASS"
                "CHECK: text_opaque PASS"
                "CHECK: text_transparent PASS"
                "CHECK: mspaint_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")
        forever95_add_qemu_test(
            NAME gui.mspaint_shapes
            APP "${gui_mspaint_use_fixture}"
            ARGS "/shapes"
            SYSTEM c_drive
            LIBRARIES "${mspaint_disk}"
            TIMEOUT 300
            LABELS "gui;mspaint;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.mspaint_shapes"
                "CHECK: mspaint_started PASS"
                "CHECK: shapes_curve PASS"
                "CHECK: shapes_polygon PASS"
                "CHECK: shapes_rounded PASS"
                "CHECK: shapes_brush PASS"
                "CHECK: shapes_wide PASS"
                "CHECK: shapes_right PASS"
                "CHECK: shapes_filled PASS"
                "CHECK: mspaint_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")
        forever95_add_qemu_test(
            NAME gui.mspaint_select
            APP "${gui_mspaint_use_fixture}"
            ARGS "/select"
            SYSTEM c_drive
            LIBRARIES "${mspaint_disk}"
            TIMEOUT 300
            LABELS "gui;mspaint;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.mspaint_select"
                "CHECK: mspaint_started PASS"
                "CHECK: select_moved PASS"
                "CHECK: select_copied PASS"
                "CHECK: select_cleared PASS"
                "CHECK: select_cut PASS"
                "CHECK: select_copy_to PASS"
                "CHECK: select_pasted PASS"
                "CHECK: mspaint_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")
        forever95_add_qemu_test(
            NAME gui.mspaint_image
            APP "${gui_mspaint_use_fixture}"
            ARGS "/image"
            SYSTEM c_drive
            LIBRARIES "${mspaint_disk}"
            TIMEOUT 600
            LABELS "gui;mspaint;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.mspaint_image"
                "CHECK: mspaint_started PASS"
                "CHECK: image_rotated PASS"
                "CHECK: image_skewed PASS"
                "CHECK: image_inverted PASS"
                "CHECK: image_undone PASS"
                "CHECK: image_cleared PASS"
                "CHECK: image_black_white PASS"
                "CHECK: mspaint_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")
        forever95_add_qemu_test(
            NAME gui.mspaint_boxes
            APP "${gui_mspaint_use_fixture}"
            ARGS "/boxes"
            SYSTEM c_drive
            LIBRARIES "${mspaint_disk}"
            TIMEOUT 300
            LABELS "gui;mspaint;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.mspaint_boxes"
                "CHECK: mspaint_started PASS"
                "CHECK: boxes_print PASS"
                "CHECK: boxes_page_setup PASS"
                "CHECK: boxes_preview PASS"
                "CHECK: boxes_help PASS"
                "CHECK: boxes_about PASS"
                "CHECK: boxes_wallpaper PASS"
                "CHECK: mspaint_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")
        forever95_add_qemu_test(
            NAME gui.mspaint_wallpaper
            APP "${gui_mspaint_use_fixture}"
            ARGS "/wallpaper"
            SYSTEM c_drive
            LIBRARIES "${mspaint_disk}"
            TIMEOUT 300
            LABELS "gui;mspaint;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.mspaint_wallpaper"
                "CHECK: mspaint_started PASS"
                "CHECK: wallpaper_tiled PASS"
                "CHECK: wallpaper_kept PASS"
                "CHECK: wallpaper_centred PASS"
                "CHECK: mspaint_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")
    endif()

    if(wordpad_ready)
        string(CONCAT wordpad_disk_entries
            "dir \"Program Files\"\n"
            "dir \"Program Files\\Accessories\"\n"
            "file \"Program Files\\Accessories\\WORDPAD.EXE\" ${wordpad_exe}\n"
            "dir WINDOWS\ndir WINDOWS\\SYSTEM\ndir WINDOWS\\TEMP\n"
            "file README.TXT ${CMAKE_CURRENT_SOURCE_DIR}/disks/hand_readme.txt\n")
        foreach(system_file IN LISTS wordpad_system_files)
            get_filename_component(system_name "${system_file}" NAME)
            string(TOUPPER "${system_name}" system_name)
            string(APPEND wordpad_disk_entries
                "file WINDOWS\\SYSTEM\\${system_name} ${system_file}\n")
        endforeach()
        file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/disks/wordpad.txt" "${wordpad_disk_entries}")
        forever95_build_disk(
            NAME wordpad
            MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/disks/wordpad.txt"
            FILES "${wordpad_exe}" ${wordpad_system_files}
                "${CMAKE_CURRENT_SOURCE_DIR}/disks/hand_readme.txt"
            OUT_VARIABLE wordpad_disk)
        # Run 12's WordPad modes' disk (ADR-259): copy B's, with WordPad in its folder,
        # its DLLs where the guest had them, and Windows Messaging as Paint's has it.
        file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/disks/w95t_wordpad.txt"
            "include ${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t_copyb.txt\n"
            "${wordpad_disk_entries}" ${w95t_mail_entries})
        forever95_build_disk(
            NAME w95t_wordpad
            MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/disks/w95t_wordpad.txt"
            FILES "${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t_copyb.txt"
                  "${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t.txt"
                  "${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t_rev.txt"
                  "${CMAKE_CURRENT_SOURCE_DIR}/disks/hand_readme.txt"
                  "${wordpad_exe}" ${wordpad_system_files}
            OUT_VARIABLE w95t_wordpad_disk)

        # WordPad used with keys, its menus and its boxes, each role's results
        # read back from the files it saves on C: (ADR-256).
        forever95_build_pe_fixture(
            NAME app_gui_wordpad_use
            SOURCE app_gui_wordpad_use.c
            DEF kernel32_gui_wordpad_use.def
            LIBRARIES user32_gui_wordpad_use.def gdi32_gui_wordpad_use.def
            PROFILE minimal
            GUI
            OUT_VARIABLE gui_wordpad_use_fixture)
        forever95_add_qemu_test(
            NAME gui.wordpad_start
            APP "${gui_wordpad_use_fixture}"
            ARGS "/start"
            SYSTEM c_drive
            LIBRARIES "${wordpad_disk}"
            TIMEOUT 240
            LABELS "gui;wordpad;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.wordpad_start"
                "COMPONENT: fat ready"
                "CHECK: volume_offered PASS"
                "LOADED: C:\\PROGRAM FILES\\ACCESSORIES\\WORDPAD.EXE"
                "LOADED: C:\\WINDOWS\\SYSTEM\\RICHED32.DLL"
                "LOADED: C:\\WINDOWS\\SYSTEM\\OLEDLG.DLL"
                "CHECK: wordpad_started PASS"
                "CHECK: wordpad_untitled PASS"
                "CHECK: wordpad_editor PASS"
                "CHECK: wordpad_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")

        # A Write file opened as Windows 95's WRITE.EXE opens one: handed to
        # WordPad through App Paths, read by the Write converter beside it,
        # shown under its name without the registered .wri (local; the title
        # and the least length from local/w16/acro3/m1/write.txt).
        forever95_local_binary(write_readme_wri "w16/acro3/carve/README.wri"
            "3064623217e82b948d2b789e358f2ef696ac6cf35daab83571ff4a7eeaeffeda")
        if(write_ready AND write_readme_wri AND EXISTS "${CMAKE_SOURCE_DIR}/local/w16/acro3/m1/write.txt")
            file(STRINGS "${CMAKE_SOURCE_DIR}/local/w16/acro3/m1/write.txt" write_expect)
            list(GET write_expect 0 write_title)
            list(GET write_expect 1 write_least)
            file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/disks/write_readme.txt"
                "${wordpad_disk_entries}"
                "file WINDOWS\\WRITE.EXE ${write_exe}\n"
                "file \"Program Files\\Accessories\\WRITE32.WPC\" ${write_converter}\n"
                "file WINDOWS\\SYSTEM\\VERSION.DLL ${FOREVER95_VERSION_LIBRARY}\n"
                "dir DOCS\n"
                "file DOCS\\Readme.wri ${write_readme_wri}\n")
            forever95_build_disk(
                NAME write_readme
                MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/disks/write_readme.txt"
                FILES "${wordpad_exe}" ${wordpad_system_files} "${write_exe}"
                      "${write_converter}" "${FOREVER95_VERSION_LIBRARY}" "${write_readme_wri}"
                      "${CMAKE_CURRENT_SOURCE_DIR}/disks/hand_readme.txt"
                OUT_VARIABLE write_readme_disk)
            file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/write_readme_input.txt"
                "C:\\WINDOWS\\WRITE.EXE C:\\DOCS\\Readme.wri\r\n"
                "C:\\DOCS\r\n"
                "${write_title}\r\n"
                "${write_least}\r\n")
            forever95_build_pe_fixture(
                NAME app_write_watch
                SOURCE app_write_watch.c
                DEF kernel32_write_watch.def
                LIBRARIES user32_write_watch.def
                PROFILE minimal
                GUI
                OUT_VARIABLE write_watch_fixture)
            forever95_add_qemu_test(
                NAME gui.write_readme
                APP "${write_watch_fixture}"
                INPUT "${CMAKE_CURRENT_BINARY_DIR}/write_readme_input.txt"
                SYSTEM c_drive
                LIBRARIES "${write_readme_disk}"
                TIMEOUT 240
                LABELS "gui;wordpad;ole;local;component"
                EXPECT
                    "TEST_BEGIN: gui.write_readme"
                    "CHECK: volume_offered PASS"
                    "LOADED: C:\\WINDOWS\\WRITE.EXE"
                    "LOADED: C:\\PROGRAM FILES\\ACCESSORIES\\WORDPAD.EXE"
                    "LOADED: C:\\PROGRAM FILES\\ACCESSORIES\\WRITE32.WPC"
                    "LOADED: C:\\WINDOWS\\SYSTEM\\VERSION.DLL"
                    "CHECK: write_started PASS"
                    "CHECK: write_handed PASS"
                    "CHECK: write_title PASS"
                    "CHECK: write_text PASS"
                    "CHECK: write_closed PASS"
                    "CHECK: space_destroyed PASS"
                    "CHECK: volumes_released PASS"
                    "TEST_RESULT: PASS"
                REJECT
                    "APP: fault"
                    "DLL_STUB:"
                    "K32_UNIMPLEMENTED:"
                    "PANIC:"
                    "USER_EXCEPTION:")
        endif()

        # M1: Acrobat Reader 3.01's installer run from its self-extractor to its
        # last box, every box answered with its default button and the README
        # closed, then what it left held to what it left on Windows 95 (W1's
        # after-install list, its links and its ACROREAD.INI; local, in
        # local/w16/acro3/m1).
        set(m1_dir "${CMAKE_SOURCE_DIR}/local/w16/acro3/m1")
        if(write_ready AND acrobat_setup AND FOREVER95_CAN_BUILD_NE_FIXTURES AND
           EXISTS "${m1_dir}/CHECKS.TXT")
            file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/disks/acrobat_setup.txt"
                "${wordpad_disk_entries}"
                "file WINDOWS\\WRITE.EXE ${write_exe}\n"
                "file \"Program Files\\Accessories\\WRITE32.WPC\" ${write_converter}\n"
                "file WINDOWS\\SYSTEM\\VERSION.DLL ${FOREVER95_VERSION_LIBRARY}\n"
                "file WINDOWS\\SYSTEM\\W16HOST.EXE ${FOREVER95_W16HOST_PROGRAM}\n"
                "dir \"WINDOWS\\Start Menu\"\n"
                "dir \"WINDOWS\\Start Menu\\Programs\"\n"
                "dir SETUP\n"
                "file SETUP\\ACROBAT3.EXE ${acrobat_setup}\n"
                "dir M1\n"
                "file M1\\CHECKS.TXT ${m1_dir}/CHECKS.TXT\n"
                "file M1\\LNK1.LNK ${m1_dir}/LNK1.LNK\n"
                "file M1\\LNK2.LNK ${m1_dir}/LNK2.LNK\n"
                "file M1\\LNK3.LNK ${m1_dir}/LNK3.LNK\n"
                "file M1\\ACROREAD.INI ${m1_dir}/ACROREAD.INI\n")
            # The IDE disk, 64 MiB: the RAM disk's store has no room for the
            # self-extractor's files, the engine's and the installed ones together.
            forever95_build_disk(
                NAME acrobat_setup
                IDE
                MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/disks/acrobat_setup.txt"
                FILES "${wordpad_exe}" ${wordpad_system_files} "${write_exe}"
                      "${write_converter}" "${FOREVER95_VERSION_LIBRARY}"
                      "${FOREVER95_W16HOST_PROGRAM}" "${acrobat_setup}"
                      "${m1_dir}/CHECKS.TXT" "${m1_dir}/LNK1.LNK" "${m1_dir}/LNK2.LNK"
                      "${m1_dir}/LNK3.LNK" "${m1_dir}/ACROREAD.INI"
                      "${CMAKE_CURRENT_SOURCE_DIR}/disks/hand_readme.txt"
                OUT_VARIABLE acrobat_setup_disk)
            file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/acrobat_setup_input.txt" "C:\\M1\\CHECKS.TXT\r\n")
            forever95_build_pe_fixture(
                NAME app_install_watch
                SOURCE app_install_watch.c
                DEF kernel32_install_watch.def
                LIBRARIES user32_install_watch.def advapi32_install_watch.def
                PROFILE minimal
                GUI
                OUT_VARIABLE install_watch_fixture)
            forever95_add_qemu_test(
                NAME gui.acrobat_setup
                APP "${install_watch_fixture}"
                INPUT "${CMAKE_CURRENT_BINARY_DIR}/acrobat_setup_input.txt"
                SYSTEM c_ide
                DRIVE acrobat_setup
                MEMORY 64
                TIMEOUT 600
                LABELS "gui;win16;wordpad;ole;local;component"
                EXPECT
                    "TEST_BEGIN: gui.acrobat_setup"
                    "CHECK: volume_offered PASS"
                    "LOADED: C:\\SETUP\\ACROBAT3.EXE"
                    "LOADED: C:\\WINDOWS\\SYSTEM\\VERSION.DLL"
                    "LOADED: C:\\WINDOWS\\SYSTEM\\OLE32.DLL"
                    "LOADED: C:\\WINDOWS\\WRITE.EXE"
                    "LOADED: C:\\PROGRAM FILES\\ACCESSORIES\\WRITE32.WPC"
                    "CHECK: install_started PASS"
                    "CHECK: install_boxes PASS"
                    "CHECK: install_readme PASS"
                    "CHECK: install_ended PASS"
                    "CHECK: install_files PASS"
                    "CHECK: install_keys PASS"
                    "CHECK: install_values PASS"
                    "CHECK: install_links PASS"
                    "CHECK: install_same PASS"
                    "CHECK: install_empty PASS"
                    "CHECK: space_destroyed PASS"
                    "CHECK: volumes_released PASS"
                    "TEST_RESULT: PASS"
                REJECT
                    "APP: fault"
                    "DLL_STUB:"
                    "K32_UNIMPLEMENTED:"
                    "PANIC:"
                    "USER_EXCEPTION:")
        endif()

        # WordPad's RTF and text saved and opened again, a new document from New's
        # box, C:\README.TXT opened.
        forever95_add_qemu_test(
            NAME gui.wordpad_files
            APP "${gui_wordpad_use_fixture}"
            ARGS "/files"
            SYSTEM c_drive
            LIBRARIES "${wordpad_disk}"
            TIMEOUT 300
            LABELS "gui;wordpad;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.wordpad_files"
                "CHECK: wordpad_started PASS"
                "CHECK: files_saved PASS"
                "CHECK: files_new PASS"
                "CHECK: files_opened PASS"
                "CHECK: files_text PASS"
                "CHECK: files_readme PASS"
                "CHECK: wordpad_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")

        # Insert's Date and Time lists today in every format, the short date
        # first, and inserts it.
        forever95_add_qemu_test(
            NAME gui.wordpad_insert
            APP "${gui_wordpad_use_fixture}"
            ARGS "/insert"
            SYSTEM c_drive
            LIBRARIES "${wordpad_disk}"
            TIMEOUT 300
            LABELS "gui;wordpad;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.wordpad_insert"
                "CHECK: wordpad_started PASS"
                "CHECK: insert_listed PASS"
                "CHECK: insert_inserted PASS"
                "CHECK: wordpad_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")

        # Bold, italic, underline, Paragraph's indent, a tab stop and bullets,
        # each read back from the RTF saved.
        forever95_add_qemu_test(
            NAME gui.wordpad_format
            APP "${gui_wordpad_use_fixture}"
            ARGS "/format"
            SYSTEM c_drive
            LIBRARIES "${wordpad_disk}"
            TIMEOUT 300
            LABELS "gui;wordpad;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.wordpad_format"
                "CHECK: wordpad_started PASS"
                "CHECK: format_styles PASS"
                "CHECK: format_indent PASS"
                "CHECK: format_tab PASS"
                "CHECK: format_bullet PASS"
                "CHECK: wordpad_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")

        # Select All, Copy (MFC records the selection's picture as a metafile of
        # text, ADR-257), Paste, Undo, Find, Replace All, Cut.
        forever95_add_qemu_test(
            NAME gui.wordpad_edit
            APP "${gui_wordpad_use_fixture}"
            ARGS "/edit"
            SYSTEM c_drive
            LIBRARIES "${wordpad_disk}"
            TIMEOUT 300
            LABELS "gui;wordpad;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.wordpad_edit"
                "CHECK: wordpad_started PASS"
                "CHECK: edit_copied PASS"
                "CHECK: edit_pasted PASS"
                "CHECK: edit_found PASS"
                "CHECK: edit_replaced PASS"
                "CHECK: edit_cut PASS"
                "CHECK: wordpad_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")

        # A word selected and dragged with the mouse before the line above it,
        # through OLE's DoDragDrop to RichEdit's own drop target (ADR-258).
        forever95_add_qemu_test(
            NAME gui.wordpad_drag
            APP "${gui_wordpad_use_fixture}"
            ARGS "/drag"
            SYSTEM c_drive
            LIBRARIES "${wordpad_disk}"
            TIMEOUT 300
            LABELS "gui;wordpad;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.wordpad_drag"
                "CHECK: wordpad_started PASS"
                "CHECK: drag_selected PASS"
                "CHECK: drag_moved PASS"
                "CHECK: wordpad_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")

        # Windows 95's OLEDLG's Paste Special after a Copy: the formats it offers,
        # cancelled. Its icon for Display As Icon is OleGetIconOfClass's, which
        # our OLE32 does not draw: the stub's line is expected, no other.
        forever95_add_qemu_test(
            NAME gui.wordpad_paste
            APP "${gui_wordpad_use_fixture}"
            ARGS "/paste"
            SYSTEM c_drive
            LIBRARIES "${wordpad_disk}"
            TIMEOUT 300
            LABELS "gui;wordpad;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.wordpad_paste"
                "CHECK: wordpad_started PASS"
                "DLL_STUB: OLE32!OleGetIconOfClass"
                "CHECK: paste_listed PASS"
                "CHECK: paste_cancelled PASS"
                "CHECK: wordpad_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB: OLE32!OleQuery"
                "DLL_STUB: OLE32!OleCreate"
                "DLL_STUB: OLE32!OleMetafilePict"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")

        # WordPad's boxes that only answer: Page Setup, Print and Print Preview
        # with no printer, Options, Insert Object, About, Help Topics; then Exit
        # with a change made, its prompt answered No.
        forever95_add_qemu_test(
            NAME gui.wordpad_boxes
            APP "${gui_wordpad_use_fixture}"
            ARGS "/boxes"
            SYSTEM c_drive
            LIBRARIES "${wordpad_disk}"
            TIMEOUT 300
            LABELS "gui;wordpad;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.wordpad_boxes"
                "CHECK: wordpad_started PASS"
                "CHECK: boxes_page_setup PASS"
                "CHECK: boxes_print PASS"
                "CHECK: boxes_options PASS"
                "CHECK: boxes_insert_object PASS"
                "CHECK: boxes_about_help PASS"
                "CHECK: boxes_exit PASS"
                "CHECK: wordpad_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")

        # The format bar's fonts: Windows 95's three TrueType families, drawn with
        # raster stand-ins until TrueType is drawn here, and Courier New at 24
        # points entered there and saved as RTF.
        forever95_add_qemu_test(
            NAME gui.wordpad_fonts
            APP "${gui_wordpad_use_fixture}"
            ARGS "/fonts"
            SYSTEM c_drive
            LIBRARIES "${wordpad_disk}"
            TIMEOUT 300
            LABELS "gui;wordpad;ole;local;component"
            EXPECT
                "TEST_BEGIN: gui.wordpad_fonts"
                "CHECK: wordpad_started PASS"
                "CHECK: fonts_listed PASS"
                "CHECK: fonts_saved PASS"
                "CHECK: wordpad_closed PASS"
                "CHECK: volume_after_run PASS"
                "CHECK: files_closed PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "DLL_STUB:"
                "K32_UNIMPLEMENTED:"
                "FAIL_REASON:"
                "PANIC:"
                "USER_EXCEPTION:")
    endif()

    # Init starts SHELL.EXE as its shell; Shut Down..., chosen from its Start
    # menu with the mouse and the keys, opens SHELL32's Shut Down box, whose
    # Enter ends the session, and init shuts down (ADR-203, ADR-220).
    get_property(shell_test_disk GLOBAL PROPERTY FOREVER95_DISK_shell)
    forever95_add_runtime_test(
        NAME runtime.shell
        INIT
        SHELL "${FOREVER95_SHELL_PROGRAM}"
        SYSTEM c_drive
        CONSOLE_VIEW
        LIBRARIES "${shell_test_disk}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/runtime_shell.script"
        INPUT_READY "RUN: waiting for input"
        LABELS "runtime;gui;input;component"
        TIMEOUT 40
        EXPECT
            "INIT: C: mounted"
            "INIT: starting SHELL.EXE"
            "RUN: waiting for input"
            "INIT: the session ended to shut down"
            "INIT: shutting down"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "INIT: press R"
            "APP: fault"
            "PANIC:")

    # A wallpaper the kept registry names shows from the session's start: init
    # sets it before it starts the shell, which finds the desktop blue where no
    # window lies (ADR-254).
    if(FOREVER95_CAN_BUILD_PE_FIXTURES)
        forever95_build_disk(
            NAME keep_wallpaper
            IDE
            MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/disks/keep_wallpaper.txt"
            FILES "${CMAKE_CURRENT_SOURCE_DIR}/disks/keep_system.reg"
                  "${CMAKE_CURRENT_SOURCE_DIR}/disks/keep_wallpaper.reg"
                  "${CMAKE_CURRENT_SOURCE_DIR}/disks/keep_wallpaper.bmp"
            OUT_VARIABLE keep_wallpaper_disk)
        forever95_build_pe_fixture(
            NAME app_init_wallpaper
            SOURCE app_init_wallpaper.c
            DEF kernel32_init_wallpaper.def
            LIBRARIES user32_init_wallpaper.def gdi32_init_wallpaper.def
            PROFILE minimal
            OUT_VARIABLE init_wallpaper_fixture)
        forever95_add_runtime_test(
            NAME runtime.wallpaper_kept
            INIT
            SHELL "${init_wallpaper_fixture}"
            SYSTEM c_drive
            LIBRARIES "${keep_wallpaper_disk}"
            INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/shut_down.txt"
            LABELS "runtime;gui;component"
            TIMEOUT 40
            EXPECT
                "INIT: the registry is kept in C:\\WINDOWS"
                "ended, exit code 0"
                "APP_EXIT: 0"
                "RUN: done"
            REJECT
                "could not"
                "APP: fault"
                "PANIC:")
    endif()

    # The kernel without the test controller runs the same window program,
    # with its arguments, from the module line, and stops when it quits.
    forever95_add_runtime_test(
        NAME runtime.gui_u02paint
        APP "${FOREVER95_W95T_U02PAINT}"
        ARGS "/auto"
        LABELS "runtime;gui;historical"
        EXPECT
            "GUI: desktop"
            "APP: entered"
            "APP_STDOUT: W95T|U02PAINT|PASS"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done")

    forever95_add_qemu_test(
        NAME gui.frame_screendump
        APP "${FOREVER95_W95T_U02PAINT}"
        ARGS "/auto"
        SCREENDUMP "${FOREVER95_SCENE_MVP1_SHA256}"
        LABELS "gui;gfx"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_FRAME_READY: scene=mvp1"
            ${scene_mvp1_expect}
        REJECT ${FOREVER95_W95T_REJECT})

    # The probes that call only what a plain window program calls are held to
    # their Windows 95 traces line for line. Two things in them came from the
    # reference machine rather than from the program: another application,
    # the runner's console, was in the foreground, so Windows 95 named its
    # window in WINDOWPOS and its thread in WM_ACTIVATEAPP, where there is
    # nothing to name here; and the mouse count is wherever the pointer was.
    set(probe_environment
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
        SKIP "\\|mouse\\|")
    forever95_add_w95t_test(Q01CREAT
        "f4690f0214e56c9a84ba459065a0c3e780d4e62d3c0bc3a43264f8803dad96c2"
        ${probe_environment})
    forever95_add_w95t_test(Q03PAINT
        "60c539a5f670c228699b93cee942e7e82f1f3516a818c948ec624b97ce2fd95a"
        ${probe_environment})
    forever95_add_w95t_test(Q04QUIT
        "ab3e7da42cfb3daae8cb2f64b9297142504dcca57b62f2eba481979e11e76db9"
        ${probe_environment})
    # Timers, held line for line but for what the clock decides. Windows 95
    # fires them on its 55 ms tick, and so do we, but each phase's first
    # interval is measured from SetTimer and holds where in a tick the timer
    # was set, which neither machine decides: the intervals are left out, and
    # Q60PROV holds the tick. Its window-less timers had other ids.
    forever95_add_w95t_test(Q05TIMER
        "9ae7f2ecf104075e3970a60510a092e2784194e490201d322fdcf0ba3030e562"
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
                "first=0x00000068|second=0x00000082" "first=0x00000080|second=0x00000081"
        SKIP "\\|mouse\\|" "\\|interval\\|"
        TIMEOUT 30)
    # When WM_TIMER comes for intervals from 1 to 300 ms: Windows 95 fires a
    # timer on its 55 ms tick, so each interval is a whole number of those
    # ticks. Each is read as the ticks it spans, wide enough for a late
    # delivery on either machine (Windows 95's own reached 66 and 122); the
    # first holds the tick's phase when the timer was set, and the steps
    # GetTickCount takes are its own resolution, not the timers'. The probe's
    # later phases are not held yet.
    set(q60prov_steps)
    foreach(field d2 d3 d4)
        list(APPEND q60prov_steps
             "\\|${field}=([3-8][0-9])(\\||$)" "|${field}=~1\\2"
             "\\|${field}=(8[5-9]|9[0-9]|1[0-4][0-9])(\\||$)" "|${field}=~2\\2"
             "\\|${field}=(3[1-6][0-9])(\\||$)" "|${field}=~6\\2")
    endforeach()
    forever95_add_w95t_test(Q60PROV
        "f1b99b6373bd6e73f3daedc81d33424817cfacce559e49799f0e0a24a9ce39d2"
        UNTIL_LINE "Q60PROV|phase|p=grip"
        SKIP "\\|env2?\\|" "\\|ticksteps\\|"
        MASK "\\|d1=[0-9]+" "|d1=*" ${q60prov_steps}
        TIMEOUT 60)
    # Clicks made by the probe itself with mouse_event, in absolute
    # coordinates: every hit test, activation, cursor, notification and
    # button command a click caused on Windows 95, held line for line.
    forever95_add_w95t_test(Q11CLICK
        "738faf650af6aa93852905fc8a843003b269d15373d081292f9f5d9e8c02afc4"
        ${probe_environment})
    # Metrics, colours, a DC's defaults and the frame's pixels. The reference
    # machine had a 24-bit display, and Program Manager behind the probe's
    # windows, where the pixels read just outside the frame show the desktop
    # here; its cascade put the CW_USEDEFAULT windows where it had got to,
    # where an empty desktop here starts in the corner.
    forever95_add_w95t_test(Q06METR
        "3d9b70162f05a9fb138261bbab3806c15cd8ff762c03b3c99a8040df4eeff331"
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
                "|bits=24|" "|bits=32|"
                "window=44,44,524,386" "window=0,0,480,342" "origin=48,67" "origin=4,23"
                "window=66,66,546,408" "window=22,22,502,364" "origin=70,89" "origin=26,45"
                "at=70,38|p0=0x00C0C0C0|p1=0x00808080" "at=70,38|p0=0x00808000|p1=0x00808000"
                "at=330,38|p0=0x00808080|p1=0x00808080" "at=330,38|p0=0x00808000|p1=0x00808000"
                "at=38,83|p0=0x00A8A8A8|p1=0x00A8A8A8" "at=38,83|p0=0x00808000|p1=0x00808000"
                "at=360,52|p0=0x00C0C0C0|p1=0x00C0C0C0|p2=0x00C0C0C0|p3=0x00C0C0C0"
                "at=360,52|p0=0x00808000|p1=0x00808000|p2=0x00808000|p3=0x00808000"
        SKIP "\\|mouse\\|"
        TIMEOUT 30)
    # Handles, and what the window calls say about windows that are gone.
    # Every handle's value depends on what the machine had made before:
    # atoms, windows, DCs and cursors are replaced by this kernel's, and the
    # relations between them (a new window is never an old one's handle, the
    # arrow is the same arrow twice) are what is held.
    forever95_add_w95t_test(Q07HANDL
        "343d8d127dc5a379a9f2500328dabe16f970c6d38eaedcf0ae5537ef9c171df4"
        REPLACE "ret=0x0000C122" "ret=0x0000C003" "ret=0x0000C127" "ret=0x0000C004"
                "hwnd=0x000001C0" "hwnd=0x00000282" "hwnd=0x000001C4" "hwnd=0x00000286"
                "hwnd=0x000001C8" "hwnd=0x0000028A" "hwnd=0x000001CC" "hwnd=0x0000028E"
                "window=0x000005FE|screen=0x000005F6" "window=0x00000409|screen=0x0000040D"
                "s5=0x0000010C" "s5=0x00000110"
                "arrow=0x0000151E|arrow_again=0x0000151E|ibeam=0x00001516"
                "arrow=0x00001500|arrow_again=0x00001500|ibeam=0x00001504"
        SKIP "\\|mouse\\|")
    # One process's view of another's windows and classes (Q08SCOPE, T1): the
    # child started with its parent's window reads it, posts to it, repaints
    # it and is refused its destruction; the parent cannot use the child's
    # class, and the child's window goes with the child. Replaced: the class
    # atoms, this kernel's as in Q07HANDL; IsWindow, which answers 1 where
    # Windows 95 gave a pointer; GetWindowRect, which answers 1 where Windows
    # 95 left 0xC9 behind, one sample too few to model; and the child's HWND,
    # posted raw in USER+102's l=. The child's lines and the parent's pump meet
    # in the order the scheduler ran them, as on Windows 95: the posted
    # messages, and the PAINT the child's InvalidateRect asked for, whenever
    # the parent's 20 ms wait next ran out. The child's end stays a barrier,
    # since it comes after an 800 ms sleep the parent's lines fall in.
    forever95_add_w95t_test(Q08SCOPE
        "4c80ad50f9b965ee1338e235cd0bae25b3c46f4bce1acbf65b272088bd87a2e5"
        UNINDEX
        REPLACE "ret=0x0000C122" "ret=0x0000C003" "ret=0x0000C127" "ret=0x0000C004"
                "|ret=0x81DF6560|" "|ret=0x00000001|" "is_window=2178901792" "is_window=1"
                "child_window_rect_parent|ret=0x000000C9" "child_window_rect_parent|ret=0x00000001"
                "|l=0x000001DC" "|l=0x00000286"
        INTERLEAVED
            "\\|child_(register|window|is_window|parent|client|find|post|invalidate|destroy|ready)"
            "\\|start\\|P\\|USER\\+10[12]\\||\\|parent_(uses_child_class_live|sees_child)\\|"
            "\\|start\\|P\\|PAINT\\|"
        LABELS process
        TIMEOUT 20)
    # What a covered window is told when it is uncovered (Q09EXPOS), held line
    # for line through every step of its timer, the last a child process whose
    # window takes b's place and which exits without destroying it (T1).
    # Replaced, as in Q29BASE: the reference machine's console (after=, the top
    # window, setup's ACTIVATEAPP thread). Left out: the parent's ticks while
    # the child lives, since how many fall before it ends depends on how fast
    # it starts. The child's lines and its parent's meet in the order the
    # scheduler ran them; the child's end stays a barrier, so the parent's
    # repaint must still follow it. In one run of four Windows 95 sent
    # WM_SYNCPAINT there; the reference holds the other three's WM_PAINT.
    forever95_add_w95t_test(Q09EXPOS
        "73be3a497bacc04d5b3526ca609b9e1807fc39ded72f1511a73f439978e829b7"
        UNINDEX
        REPLACE "after=other" "after=null" "|top|window=other" "|top|window=b"
                "setup|S|ACTIVATEAPP|a|w=1|l=tid" "setup|S|ACTIVATEAPP|a|w=1|l=0"
                "setup|S|ACTIVATEAPP|other|w=1|l=tid" "setup|S|ACTIVATEAPP|other|w=1|l=0"
        SKIP "\\|mouse\\|" "\\|child_runs\\|[0-9]+\\|[GD]\\|TIMER\\|"
        INTERLEAVED "\\|(child|cs)\\||\\|paint\\|window=c\\|" "\\|child_runs\\|"
        LABELS process
        TIMEOUT 30)
    # Child windows, STATIC and BUTTON, read back through the screen's DC:
    # every edge, face and scan. Their text is in the System font, whose copy
    # in the committed tree is Wine's, not every letter of which is Windows
    # 95's; there the scans that cross it and the counts of inked pixels are
    # left out. With Windows 95's own fonts (a local assets build) they hold.
    set(q10child_skip "\\|mouse\\|")
    if(NOT FOREVER95_WIN95_FONTS)
        list(APPEND q10child_skip "\\|run\\|scan=(static_e|button_r|button_c)\\|" "\\|ink\\|")
    endif()
    forever95_add_w95t_test(Q10CHILD
        "2a4d7963b864c3b8705ad578ac583b2a521a5af6e961b7cde34139d6e11474d2"
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
        SKIP ${q10child_skip})
    # A BUTTON superclassed through GetClassInfoA and CallWindowProcA, pressed,
    # released, dragged off and back by the probe's own mouse_event: every
    # message, state and pixel of the button's edges and caption, held line
    # for line. In the committed tree, where the System font is Wine's copy,
    # the row through the caption and the count of its ink are left out.
    set(q12butn_skip "\\|mouse\\|")
    if(NOT FOREVER95_WIN95_FONTS)
        list(APPEND q12butn_skip "\\|run\\|scan=row\\|at=[0-9]+,99\\|" "\\|ink\\|")
    endif()
    forever95_add_w95t_test(Q12BUTN
        "a0d602a6c7e551e1c711a859cfbcc20530eb65b8f0b82ee362055d0912eae79c"
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
        SKIP ${q12butn_skip}
        TIMEOUT 30)
    # Keys pressed by the probe itself with keybd_event: every key message,
    # character, key state, focus change and system command Windows 95 made
    # of them, held line for line. Every key's toggle bit counts its
    # presses, and the reference machine's A and semicolon keys had been
    # pressed an odd number of times since it booted, as typing the command
    # that started the run does. Its seventeen timer steps take ten seconds.
    forever95_add_w95t_test(Q13KEYS
        "460bee92ef776b8d1b5a12d867f7cfc89f9d9f8fd42ccc2cc2d98435bd8bc50e"
        ${probe_environment}
        TOGGLED 0041 - 00BA -
        TIMEOUT 20)
    # The probe's own drawing read back with GetPixel: every figure's pixels
    # and every object call's answer, held line for line. The figures whose
    # pixels are PROVISIONAL (ADR-092) are left out on both sides: a wide
    # diagonal and the ellipses the fit draws a pixel narrower on a few rows.
    # In the committed tree, so is the one row of its "Ag" where the System
    # font's A, Wine's, is a pixel wider on each side than Windows 95's.
    set(q14gdi_skip "\\|mouse\\|"
        "\\|px\\|fig=(w3_d|e_18x8|e_8x18|e_20|e_w2|e_w3|g03_ellipse)\\|")
    if(NOT FOREVER95_WIN95_FONTS)
        list(APPEND q14gdi_skip "\\|px\\|fig=t_transp\\|y=9\\|")
    endif()
    forever95_add_w95t_test(Q14GDI
        "4a7c4895dcaf3711849b08e2b71ac20f13a77cad281bc5de8ab157277b426ece"
        SKIP ${q14gdi_skip}
        TIMEOUT 60)

    # The probe's own drags, caption buttons and Alt+F4 with mouse_event and
    # keybd_event, and its reads of the frame through DefWindowProcA and
    # GetPixel: every hit test, frame pixel and message Windows 95 made of
    # them, held line for line (ADR-094..096). The system menu's icon is
    # Windows 95's logo there, so the rows of the frame's corner it crosses
    # are not in the reference trace and are left out here.
    forever95_add_w95t_test(Q15NCWIN
        "69135ed7888f8b21920af95f29939809814193966307ac5075499cbdf0db9187"
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
        SKIP "\\|mouse\\|" "\\|px\\|w=(a|d)\\|y=([3-9]|1[0-9]|2[01])\\|x=0\\|"
        TIMEOUT 60)

    # A form's text box, sunken edge, default button and dialog keys (ADR-097,
    # ADR-098), typed into and clicked by the probe itself: every message its
    # window was sent, every GetMessageA, and every selection and focus, held
    # in order. The caret blinks on WM_SYSTIMER (0x0118) at points that depend
    # on timing, so those messages, the order lines and the per-phase indices
    # are left out on both sides, and so is IsDialogMessageA's answer line,
    # which follows every message alike. In the committed tree, where the
    # System font is Wine's copy, the rows the buttons' text crosses are left
    # out too.
    set(q16edit_skip "\\|mouse\\|" "\\|0118\\|" "\\|idm\\|")
    if(NOT FOREVER95_WIN95_FONTS)
        list(APPEND q16edit_skip
             "\\|px\\|w=(ok|cancel|ok_tab2|cancel_tab2)\\|y=([5-9]|1[0-7])\\|")
    endif()
    forever95_add_w95t_test(Q16EDIT
        "0f93a7a6a742ab44f0d7f14ca8032675e81a8bd8295c03289977f4bc38932434"
        UNINDEX
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
        SKIP ${q16edit_skip}
        TIMEOUT 60)
    forever95_add_w95t_test(U11FORM
        "1848aa3927fe4e03443154237d4c733fa0d200021846001be5ca11618fd59b5c")

    # Resources, a menu bar and a dialog made from a template with a class of
    # its own, as the Calculator's WinMain uses them (ADR-103, ADR-104), held
    # line for line and pixel for pixel. Handles and atoms are on raw lines,
    # which are left out. What is left is decided by the machine: the reference
    # machine's cascade put the dialog at 88,88 where an empty desktop here
    # puts it at 0,0; it numbered the dialog's menu and popup in a way of its
    # own, and its GetClassInfoA answered a copy of the menu's name where this
    # one answers the program's own pointer (PROVISIONAL).
    forever95_add_w95t_test(Q18RES
        "e0a2cac28cddff32f931758f31de555e294c6f03f8018649e9d6322673d4f446"
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
                "pos=88,88" "pos=0,0" "rc=88,88,394,276" "rc=0,0,306,188"
                "origin=91,129" "origin=3,41" "pos=91,129" "pos=3,41"
                "menu_same=0" "menu_same=1"
                "w=0x00000138" "w=0x00002019" "w=0x00000140" "w=0x00002021"
        SKIP "\\|mouse\\|" "\\|raw\\|"
        ALSO_CPU 486)

    # The Calculator's drawing and window calls (Q19DRAW): edges, frame
    # controls, FillRect, SetWindowPos and EnableWindow. The reference had
    # TSTRUN's console in the foreground (after=, l=tid, top=), and the
    # app-starting cursor up when the probe began.
    # FillRect's answers there are nonzero numbers of no evident meaning, and
    # DFC_CAPTION is not drawn here (PROVISIONAL). What a child moved from
    # partly under another window keeps of its pixels is not modelled
    # (PROVISIONAL): Windows 95 left 10,10,60,30 of it to paint.
    forever95_add_w95t_test(Q19DRAW
        "3f479d338dbfc303d2f395b1cb8ac9d322e6833e091bae85a34f57225716cc22"
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
                "rc=286,167,392,273|active=b|top=other" "rc=286,167,392,273|active=b|top=a"
                "rc=10,10,60,30|active=b|top=other" "rc=16,27,60,30|active=b|top=b"
                "|active=b|top=other" "|active=b|top=b"
                "prev=other|back" "prev=arrow|back"
                "f=color1|r=1726" "f=color1|r=1" "f=color0|r=1706" "f=color0|r=1"
                "f=sysbrush|r=1562" "f=sysbrush|r=1" "f=stock|r=1470" "f=stock|r=1"
                "f=white|r=1454" "f=white|r=1" "f=null_brush|r=1474" "f=null_brush|r=1"
                "f=created|r=2166" "f=created|r=1" "f=zero|r=1534" "f=zero|r=1"
                "f=inverted|r=2166" "f=inverted|r=1"
        SKIP "\\|f=caption\\|" "\\|pxq?\\|f=type9\\|"
        ALSO_CPU 486)

    # The menu bar's loop and TrackPopupMenuEx (Q20MENU). Menu handles and the
    # menu window's are Windows 95's own there; one line prints what
    # GetWindowRect(NULL) left on the probe's stack. In the committed tree the
    # menus' pixel rows are left out: their text is Wine's glyphs. Its run
    # takes 7 to 9 seconds, so it has more than the default 10.
    set(q20menu_skip "\\|popup\\|f=edit\\|w=null\\|")
    if(NOT FOREVER95_WIN95_FONTS)
        list(APPEND q20menu_skip "\\|px\\|")
    endif()
    forever95_add_w95t_test(Q20MENU
        "9208c5dd5de8193381f8a62636f328d6c5c922cd15183a9462087385d98a998b"
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
                "0x00000158" "0x00002009" "0x0000015C" "0x0000200D"
                "0x00000160" "0x00002011" "0x00000154" "0x00002005"
                "l=0x00000088" "l=0x0000037E"
        SKIP ${q20menu_skip}
        TIMEOUT 30
        ALSO_CPU 486)

    # Menus by level (Q82MENU, run 9): one binary, four entries. What no rule
    # decides is masked: the system menu window's rectangle left by the
    # menus before the run, the phases' times, the CRCs of pixels (the shots'
    # job), a default popup item's handle by command, the garbage a NULL
    # window leaves in GetMenuItemRect's RECT, and the width Windows 95 gave
    # an owner-drawn popup's first WM_MEASUREITEM. The hover's delays are read
    # as 55 ms steps, a step either side. draw2, owner-drawn items beside a
    # string item, is 85 pixels across on Windows 95 and 66 here: its widths
    # are masked until a probe tells the rule.
    # Q82MEX's last part reads REGEDIT.EXE's menus from C:\WINDOWS: with the
    # local copy the test runs on a disk that holds it, and holds them too.
    set(q82_id "36ea00b10a2a147df7839c9910cc1057d662115776e79382eaf7dfe7b3420185")
    set(q82_masks
        "(\\|lv\\|f=start\\|w=p0\\|z=0\\|v=0\\|rc=)[-0-9,]+" "\\1*"
        "(\\|endt\\|f=[a-z_0-9]+\\|)idle=[0-9]+\\|ms=[0-9]+" "\\1*"
        "(\\|shot\\|f=MN[0-9]+\\|)file=[01]\\|crc=0x[0-9A-F]+" "\\1*"
        "(\\|(pc|shotw)\\|.*crc=)0x[0-9A-F]+" "\\1*")
    forever95_add_w95t_test(Q82MENU "${q82_id}"
        MASK ${q82_masks}
        SKIP "\\|env2?\\|"
        TIMEOUT 150
        LABELS gui)
    forever95_add_w95t_test(Q82MDRW "${q82_id}"
        MASK ${q82_masks}
             "(\\|hov3?\\|k=[0-9]\\|)sel=[0-9]+\\|init=[0-9]+\\|vis=[0-9]+\\|t55=[789]"
             "\\1sel=*|init=*|vis=*|t55=~8"
             "(\\|hcl\\|k=[0-9]\\|)vis=[0-9]+\\|t55=[789]" "\\1vis=*|t55=~8"
             "(\\|omi\\|t=1\\|cid=0\\|item=13[01]0\\|w=)[0-9]+" "\\1*"
             "(\\|odi\\|m=draw2\\|.*\\|rc=[0-9]+,[0-9]+,)[0-9]+" "\\1*"
             "(\\|lv\\|f=odraw\\.[23]\\|w=p2\\|z=0\\|v=1\\|rc=[0-9]+,[0-9]+,)[0-9]+" "\\1*"
             "(\\|ir\\|f=odraw\\.2\\|m=draw2\\|i=[0-9]\\|r=1\\|rc=[0-9]+,[0-9]+,)[0-9]+" "\\1*"
             "(\\|pc\\|f=MN05\\|l=2\\|w=p2\\|rc=[0-9]+,[0-9]+,)[0-9]+" "\\1*"
             "(\\|shotw\\|f=MN05\\|c=#32768\\|r=160,90,)[0-9]+" "\\1*"
        SKIP "\\|env2?\\|"
        TIMEOUT 150
        LABELS gui)
    set(q82_ex_masks
        "(\\|dfi\\|f=d\\.pos4\\|p=0x00000004\\|e=kept\\|c=)0x[0-9A-F]+" "\\1*"
        "(\\|rct\\|f=nowin\\|r=0\\|e=kept\\|rc=)[-0-9,]+" "\\1*")
    set(q82_regedit_sha256 "${regedit_sha256}")
    forever95_local_binary(q82_regedit "apps/REGEDIT.EXE" "${q82_regedit_sha256}")
    if(q82_regedit STREQUAL "")
        forever95_add_w95t_test(Q82MEX "${q82_id}"
            MASK ${q82_masks} ${q82_ex_masks}
            SKIP "\\|env2?\\|"
            UNTIL_LINE "Q82MEX|rg|"
            TIMEOUT 120
            LABELS gui)
    else()
        forever95_add_w95t_test(Q82MEX "${q82_id}"
            DISK w95t_windows
            LOCAL_WINDOWS "apps/REGEDIT.EXE" "${q82_regedit_sha256}"
            MASK ${q82_masks} ${q82_ex_masks}
            SKIP "\\|env2?\\|"
            TIMEOUT 150
            LABELS "gui;local")
    endif()
    # Windows 95 loads REGEDIT.EXE as data and as a library both; an EXE is
    # no library here (PeNotDll), so those two children are left out.
    forever95_add_w95t_test(Q82RISK "${q82_id}"
        SKIP "\\|env2?\\|" "\\|kid2?\\|f=(datafile|library)\\|"
        TIMEOUT 120
        LABELS gui)

    # The right and middle buttons and context menus (Q26RBTN). Left out: the
    # colours the multi-line box asks for as it is first shown, which Windows
    # 95's asks for while it erases and this one while it paints; the probe's
    # watchdog and the loops' first idle; the caret's timer; what a box's
    # context menu repaints as it closes, which follows Windows 95's saved
    # bits; and the menus' pixel rows, which start a pixel left of the menu,
    # where Windows 95 still showed the box's caret (and in the committed tree
    # are Wine's glyphs). Menu handles are Windows 95's own there, and
    # EM_GETSEL's pointers are on the probe's stack.
    forever95_add_w95t_test(Q26RBTN
        "699d391e7538d3f726f611a138021f5642dfa639b324404926a88d833166c39a"
        UNINDEX
        REPLACE "after=other" "after=null" "|l=tid" "|l=0" "0x000001B4" "0x00002005"
                "0x000001BC" "0x00002019" "0x000001C4" "0x0000201D" "0x000001CC" "0x00002021"
                "0x000001D4" "0x00002025" "0x000001EC" "0x00002031"
                "w=0x0063FC04|l=0x0063FC08" "w=0x0055FEDC|l=0x0055FEE0"
                "w=0x0063F790|l=0x0063F794" "w=0x0055FE94|l=0x0055FE98"
                "w=0x0063F78C|l=0x0063F790" "w=0x0055FE94|l=0x0055FE98"
                "caption_r|S|INITMENU|a|w=0x00000080" "caption_r|S|INITMENU|a|w=0x00002009"
                "w=0x00000084|l=0xFFFF0000" "w=0x0000200D|l=0xFFFF0000"
                "keys_a|S|INITMENU|a|w=0x00000080" "keys_a|S|INITMENU|a|w=0x00002011"
                "w=0x20900000|l=0x00000080" "w=0x20900000|l=0x00002011"
        SKIP "\\|show\\|[0-9]+\\|[SR]\\|CTLCOLOREDIT\\|" "\\|watchdog\\|"
             "\\|idle\\|to=a\\|n=1\\|kind=2\\|l=null$" "\\|0118\\|" "\\|px\\|"
             "\\|(edit_[a-z]+|memo_[a-z]+|empty_setup|memo_setup)\\|[0-9]+\\|[SRGD]\\|(NCPAINT|ERASEBKGND|PAINT|CTLCOLOREDIT|GETTEXT)\\|"
        TIMEOUT 120
        ALSO_CPU 486)

    # Keyboard menus and the system menu (Q27KMENU). Menu handles are Windows
    # 95's own there, the menu window's handle and WM_NEXTMENU's pointer are
    # its own, and a window that never asked for its system menu is shown a
    # shared one there (0x80) and a fresh one here. Its maximize and restore
    # drew the frame with a region where this one says 1. Its pointer sat in
    # the screen's corner, where the host put it back after each keyboard move
    # and size, so neither the pointer read as those loops end nor what this
    # one's pointer, left where the loop put it, then hovers over is held. Also
    # left out: the frame and background window b had repainted as it rose from
    # under another program's window (kbd_size), and the pixel rows of the
    # caption's icon, Windows 95's logo there, and of what showed below b's
    # popup, b itself there and the desktop here (in the committed tree the
    # menus' text is Wine's glyphs too). With Windows 95's pictures and fonts,
    # the rows of the close box grayed with the system menu's Close, and given
    # back by GetSystemMenu(TRUE), are held.
    set(q27kmenu_px_skip "\\|px\\|" "\\|pxq\\|")
    if(FOREVER95_WIN95_FONTS)
        set(q27kmenu_px_skip
            "\\|pxq?\\|f=(armed|b_armed|b_down|down|escaped|f10|file|gray|icon|left2|left3|max|right|system)\\|")
    endif()
    forever95_add_w95t_test(Q27KMENU
        "aef3d5651ec1946373bb613eadf4419a2714c245eb66c26c8b065fdfbc1a7635"
        UNINDEX
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
                "|l=0x000001F0" "|l=0x00002001" "|w=0x000001F0" "|w=0x00002001"
                "|l=0x000001F4" "|l=0x00002005" "|w=0x000001F4" "|w=0x00002005"
                "|l=0x00000200" "|l=0x00002011" "|l=0x00000204" "|l=0x00002015"
                "|w=0x00000204" "|w=0x00002015" "|h=0x00000204" "|h=0x00002015"
                "|h=0x0000020C" "|h=0x00002025"
                "|w=0x00000080|l=0x00000000" "|w=0x00002019|l=0x00000000"
                "|l=0x00000080" "|l=0x00002019" "|w=0x00000084" "|w=0x0000201D"
                "|l=0x00000084" "|l=0x0000201D" "|l=0x00000088" "|l=0x0000037E"
                "w=0x00000025|l=0x0063F7D0" "w=0x00000025|l=0x0055FE98"
                "w=0x00000027|l=0x0063F74C" "w=0x00000027|l=0x0055FE98"
                "w=0x00000025|l=0x0063F74C" "w=0x00000025|l=0x0055FE98"
                "sys_max|S|NCPAINT|a|rgn=set" "sys_max|S|NCPAINT|a|w=1"
                "max_dump|S|NCPAINT|a|rgn=set" "max_dump|S|NCPAINT|a|w=1"
        SKIP ${q27kmenu_px_skip}
             "\\|cursor\\|at=exit\\|"
             "\\|kbd_move(_esc)?\\|[0-9]+\\|[SGDR]\\|NCMOUSEMOVE\\|"
             "\\|kbd_move(_esc)?\\|[0-9]+\\|R\\|(NCHITTEST|SETCURSOR)\\|"
             "\\|kbd_move\\|[0-9]+\\|S\\|NCHITTEST\\|a\\|pt=247,52$"
             "\\|kbd_move\\|[0-9]+\\|S\\|SETCURSOR\\|a\\|w=a\\|hit=2\\|"
             "\\|kbd_move_esc\\|[0-9]+\\|S\\|NCHITTEST\\|a\\|pt=247,70$"
             "\\|kbd_move_esc\\|[0-9]+\\|S\\|SETCURSOR\\|a\\|w=a\\|hit=5\\|"
             "\\|kbd_size\\|[0-9]+\\|[SR]\\|(NCPAINT|GETTEXT|ERASEBKGND)\\|"
        TIMEOUT 120
        ALSO_CPU 486)

    # Dialog procedures, DefDlgProcA, DialogBoxParamA and the list box
    # (Q28DLG). The reference machine's console was in the foreground, so a
    # top window's after= and ACTIVATEAPP's thread are replaced and the
    # windows' creation and first show are left out. An after= naming dialog
    # b when it is past the probe's eight names is the same "other" on both
    # sides, and kept. Replaced: handles Windows 95 gave that this one gives
    # otherwise (the dialog's font; the controls and dialogs past the
    # probe's eight names; WM_DELETEITEM's struct on the stack), IsWindow's
    # non-1 TRUE, and the key lParam bit the reference keyboard set. The list
    # box's pixel rows are left out: Windows 95 drew its WS_BORDER as a sunken
    # 3-D edge, which this window system does not (its items' rows agree).
    forever95_add_w95t_test(Q28DLG
        "eb3bc4a0d7ba8792464db2584ab458b93a25ebb33a8190e6d40c2df7d95bed45"
        UNINDEX
        REPLACE "|a|after=other" "|a|after=null" "|b|after=other" "|b|after=null"
                "|other|after=other" "|other|after=null"
                "|l=tid" "|l=0"
                "|up=0|rsv=4" "|up=0" "|up=1|rsv=4" "|up=1"
                "SETFONT|a|w=0x0000010C" "SETFONT|a|w=0x00000110"
                "|l=0x0063FA0E" "|l=0x0055FE88"
                "alive=2178901468" "alive=1"
                "INITDIALOG|b|w=0x000003E0" "INITDIALOG|b|w=0x000002AA"
                "INITDIALOG|other|w=0x000003F0" "INITDIALOG|other|w=0x000002BA"
                "INITDIALOG|other|w=0x00000400" "INITDIALOG|other|w=0x000002CA"
                "|l=0x000003FC" "|l=0x000002C6"
        SKIP "\\|(create|show)\\|" "\\|px\\|" "\\|pxq\\|"
        TIMEOUT 120
        ALSO_CPU 486)

    # Rectangles, window queries, enumeration, class longs, properties,
    # placement and menus built at run time (Q29BASE). Replaced: the
    # reference machine's console (after=, the top window, ACTIVATEAPP's
    # thread), the frame region a moved frame is told (as in Q27KMENU), the
    # class atom and a popup's handle, and the odd length a refused
    # GetWindowPlacement left behind. In the committed tree the menu bar's
    # pixels are left out: its text is Wine's glyphs.
    set(q29base_skip)
    if(NOT FOREVER95_WIN95_FONTS)
        set(q29base_skip SKIP "\\|px\\|")
    endif()
    forever95_add_w95t_test(Q29BASE
        "81bf235dbf3e105fdbffeb35d1c5a888ba89c73696749a6e1178acbcde605387"
        UNINDEX
        REPLACE "after=other" "after=null" "|l=tid" "|l=0" "|top=other" "|top=o"
                "place|D|NCPAINT|m|rgn=set" "place|D|NCPAINT|m|w=1"
                "|r=0x0000C122|" "|r=0x0000C003|" "|id=0x00000234" "|id=0x00002005"
                "|len=65536|" "|len=0|"
        ${q29base_skip}
        TIMEOUT 120
        ALSO_CPU 486)

    # DrawTextA, the outlines, carets, RedrawWindow, ValidateRect,
    # WM_SETREDRAW and ScrollWindowEx (Q30DRAW). Replaced, as the reference
    # machine's: its console (after=, ACTIVATEAPP's thread); its 24-bit
    # screen (the display line); DrawFocusRect's answer, a handle of its
    # own; and the brushes' handles.
    forever95_add_w95t_test(Q30DRAW
        "2d5e12b536b52f76bc4e7f6e543c972e5afe3ed127f5f93fbb77800bf2791ec3"
        UNINDEX
        REPLACE "show|S|WINDOWPOSCHANGING|s|after=other" "show|S|WINDOWPOSCHANGING|s|after=null"
                "show|S|WINDOWPOSCHANGED|s|after=other" "show|S|WINDOWPOSCHANGED|s|after=null"
                "show|S|WINDOWPOSCHANGING|m|after=other" "show|S|WINDOWPOSCHANGING|m|after=null"
                "show|S|WINDOWPOSCHANGED|m|after=other" "show|S|WINDOWPOSCHANGED|m|after=null"
                "show|S|WINDOWPOSCHANGING|p|after=other" "show|S|WINDOWPOSCHANGING|p|after=null"
                "show|S|WINDOWPOSCHANGED|p|after=other" "show|S|WINDOWPOSCHANGED|p|after=null"
                "scr_cover|D|WINDOWPOSCHANGING|w|after=other" "scr_cover|D|WINDOWPOSCHANGING|w|after=null"
                "scr_cover|D|WINDOWPOSCHANGED|w|after=other" "scr_cover|D|WINDOWPOSCHANGED|w|after=null"
                "|l=tid" "|l=0"
                "bits=24|planes=1" "bits=32|planes=1"
                "|r=1550|" "|r=1|" "|r2=1550|" "|r2=1|"
                "f=highlight|r=1758" "f=highlight|r=2100" "|r=2166|" "|r=1627|"
        TIMEOUT 120
        ALSO_CPU 486)

    # DeferWindowPos, dialogs from templates in memory, DLGTEMPLATEEX,
    # DS_CENTER and DS_CONTROL, arrows in a dialog, WM_NEXTDLGCTL,
    # SystemParametersInfoA, SwitchToThisWindow, SetCursorPos and
    # RegisterClipboardFormatA (Q31DLGX). Replaced, as the reference
    # machine's: its console (after= where this kernel has nothing; a window
    # of the probe's own stays named), ACTIVATEAPP's thread, the key
    # messages' reserved bit, handles (the dialog font, the dialogs, g's
    # controls and m), SetCursorPos's answer, and
    # the atoms the format names got. Left out: small_cursor's repaint of m
    # and its children, which another program's window covered there while
    # m was at the bottom.
    forever95_add_w95t_test(Q31DLGX
        "c0aecfab883c70f2db214fd3ecdd4e67a9b935571f6e92d27692f987d6ed733e"
        UNINDEX
        REPLACE "show|S|WINDOWPOSCHANGING|n|after=other" "show|S|WINDOWPOSCHANGING|n|after=null"
                "show|S|WINDOWPOSCHANGED|n|after=other" "show|S|WINDOWPOSCHANGED|n|after=null"
                "show|S|WINDOWPOSCHANGING|m|after=other" "show|S|WINDOWPOSCHANGING|m|after=null"
                "show|S|WINDOWPOSCHANGED|m|after=other" "show|S|WINDOWPOSCHANGED|m|after=null"
                "defer_raise|D|WINDOWPOSCHANGING|n|after=other" "defer_raise|D|WINDOWPOSCHANGING|n|after=null"
                "defer_raise|D|WINDOWPOSCHANGED|n|after=other" "defer_raise|D|WINDOWPOSCHANGED|n|after=null"
                "defer_cdplayer|D|WINDOWPOSCHANGING|m|after=other" "defer_cdplayer|D|WINDOWPOSCHANGING|m|after=null"
                "defer_cdplayer|D|WINDOWPOSCHANGED|m|after=other" "defer_cdplayer|D|WINDOWPOSCHANGED|m|after=null"
                "ind_create|X|WINDOWPOSCHANGING|d|after=other" "ind_create|X|WINDOWPOSCHANGING|d|after=null"
                "ind_modal|X|WINDOWPOSCHANGING|b|after=other" "ind_modal|X|WINDOWPOSCHANGING|b|after=null"
                "arr_setup|X|WINDOWPOSCHANGING|g|after=other" "arr_setup|X|WINDOWPOSCHANGING|g|after=null"
                "|l=tid" "|l=0" "|up=0|rsv=4" "|up=0" "|up=1|rsv=4" "|up=1"
                "w=0x0000010C|l=0x00000000" "w=0x00000110|l=0x00000000"
                "cursor|r=3|" "cursor|r=1|" "|next=5" "|next=1"
                "first=0x0000CEEE" "first=0x0000C100" "|l=0xC8" "|l=0xC0" "|l=0x08" "|l=0x00"
                "w=0x000004E4|" "w=0x0000031E|" "w=0x000004E8|" "w=0x00000322|"
                "w=0x000004EC|" "w=0x00000326|" "w=0x000004F0|" "w=0x0000032A|"
                "w=0x000004F4|" "w=0x0000032E|" "w=0x000004F8|" "w=0x00000332|"
                "w=0x000004FC|" "w=0x00000336|" "w=0x00000500|" "w=0x0000033A|"
                "w=0x00000504|" "w=0x0000033E|" "w=0x00000508|" "w=0x00000342|"
                "small_switch|D|WINDOWPOSCHANGING|n|after=other" "small_switch|D|WINDOWPOSCHANGING|n|after=null"
                "small_switch|D|WINDOWPOSCHANGED|n|after=other" "small_switch|D|WINDOWPOSCHANGED|n|after=null"
                "small_switch|D|WINDOWPOSCHANGING|m|after=other" "small_switch|D|WINDOWPOSCHANGING|m|after=null"
                "small_switch|D|WINDOWPOSCHANGED|m|after=other" "small_switch|D|WINDOWPOSCHANGED|m|after=null"
                "small_cursor|D|WINDOWPOSCHANGING|m|after=other" "small_cursor|D|WINDOWPOSCHANGING|m|after=null"
                "small_cursor|D|WINDOWPOSCHANGED|m|after=other" "small_cursor|D|WINDOWPOSCHANGED|m|after=null"
                "w=0x00000448|" "w=0x00000282|" "|w=0x00000468|" "|w=0x000002A2|"
                "|w=0x000004B8|" "|w=0x000002F2|" "|l=0x00000474" "|l=0x000002AE"
                "|l=0x00000490" "|l=0x000002CA" "|l=0x000004A4" "|l=0x000002DE"
                "|l=0x000004C4" "|l=0x000002FE" "|l=0x000004C8" "|l=0x00000302"
                "|l=0x000004D0" "|l=0x0000030A"
        SKIP "\\|small_cursor\\|[0-9]+\\|[SGDR]\\|(NCPAINT|ERASEBKGND|PAINT|GETTEXT)\\|"
        TIMEOUT 120
        ALSO_CPU 486)

    # Scroll bar controls (Q32SBAR). Replaced, as the reference machine's:
    # its console (after=) and ACTIVATEAPP's thread; the system classes'
    # atoms, the Edit class's I-beam and the dialog class's style and brush,
    # which this window system keeps its own way. Masked: nTrackPos away
    # from a drag, which is whatever the system's last drag left, and the
    # fields of the SCROLLINFO that SetScrollPos and SetScrollRange send
    # which they do not set, which Windows 95 leaves as its stack had them.
    # Left out: the colour of the focus rectangles' dots, which Windows 95
    # draws in the DC's colours (black on a check box's face) where this
    # DrawFocusRect inverts; where they are is held.
    forever95_add_w95t_test(Q32SBAR
        "e496bd4a60b6065b14e045aa4b4df7a66ab51384fe5a0c77b73487c9e967b000"
        UNINDEX
        REPLACE "|after=other|" "|after=null|" "|l=tid" "|l=0"
                "cls|n=Edit|r=1|style=0x00000088|cls=0|wnd=6|brush=0|arrow=0"
                "cls|n=Edit|r=1|style=0x00000088|cls=0|wnd=6|brush=0|arrow=1"
                "cls|n=#32770|r=1|style=0x00002808|cls=0|wnd=30|brush=0"
                "cls|n=#32770|r=1|style=0x00000800|cls=0|wnd=30|brush=16"
                "atom=0x0000C03E" "atom=0x00000084"
                "f=Button|made=set|r=0x0000C02A" "f=Button|made=set|r=0x0000C001"
                "f=Edit|made=set|r=0x0000C032" "f=Edit|made=set|r=0x0000C002"
                "f=Static|made=set|r=0x0000C02E" "f=Static|made=set|r=0x0000C000"
                "f=ListBox|made=set|r=0x0000C036" "f=ListBox|made=set|r=0x00000083"
        MASK "track=-?[0-9]+" "track=*"
             "mask=0x00001004\\|min=-?[0-9]+\\|max=-?[0-9]+\\|page=[0-9]+"
             "mask=0x00001004|min=*|max=*|page=*"
             "(mask=0x00000001\\|min=-?[0-9]+\\|max=-?[0-9]+\\|)page=[0-9]+\\|pos=-?[0-9]+"
             "\\1page=*|pos=*"
        SKIP "\\|focus1\\|" "\\|fdiff\\|"
        TIMEOUT 120
        ALSO_CPU 486)

    # Combo boxes (Q33COMBO). Replaced, as the reference machine's: its
    # console (after=) and ACTIVATEAPP's thread; its keyboard, which set
    # lParam's bit 27 (rsv=4); the ComboBox class's atom, which this window
    # system fixes at its template ordinal; and the MDIClient class, not
    # made yet. Left out: the paints after the dialog was moved partly off the
    # screen and back, which Windows 95 sends from inside SetWindowPos and
    # this kernel does not yet (the drops' placement is held); and in the
    # committed tree, whose MS Sans Serif is Wine's copy, the text rows of the
    # drop-down list's field.
    set(q33combo_skip "\\|place\\|[0-9]+\\|[SGDRX]\\|")
    if(NOT FOREVER95_WIN95_FONTS)
        list(APPEND q33combo_skip "\\|px\\|f=cl_(shut|focus)\\|y=([5-9]|1[0-4])\\|")
    endif()
    forever95_add_w95t_test(Q33COMBO
        "a8cf2af78de94f57b1cd02553797e6986a30f476cdf97948e6c7aad887f38823"
        UNINDEX
        REPLACE "|after=other|" "|after=null|" "|l=tid" "|l=0"
                "|up=0|rsv=4" "|up=0" "|up=1|rsv=4" "|up=1"
                "atom=0x0000C048" "atom=0x00000085"
                "n=MDIClient|r=1|style=0x00000000|cls=0|wnd=22|brush=13|arrow=1"
                "n=MDIClient|r=0|style=0x00000000|cls=0|wnd=0|brush=0|arrow=0"
        SKIP ${q33combo_skip}
        TIMEOUT 120
        ALSO_CPU 486)

    # Bitmaps and memory DCs (Q34BMP, ADR-139..142). The reference screen
    # had 24 bits a pixel where this one has 32: what a bitmap made for the
    # screen says of its depth and rows is replaced, line by line (CreateBitmap
    # at 24 bits stays 24 here too). Replaced also: the rows of a DIB section
    # nothing wrote, which held an earlier section's bytes there and zeroes
    # here, and the pixels of OBM_CLOSE, OBM_CHECKBOXES and OBM_BTNCORNERS,
    # the three system bitmaps not yet drawn as Windows 95 draws them
    # (gui_obm.c). Left out: the environment lines, and GetDIBits at 32 bits,
    # whose layout fits nothing tried (PROVISIONAL).
    forever95_add_w95t_test(Q34BMP
        "e2459f02e434a235b471fc95f15a0a098bf342bad40c5b0d4acc49f146bdc845"
        REPLACE "|bpp=24|pl=1|ncol=-1|" "|bpp=32|pl=1|ncol=-1|"
                "type=21072|size=13,7|wb=40|pl=1|bpp=24" "type=21072|size=13,7|wb=52|pl=1|bpp=32"
                "size=1024,1|wb=3072|pl=1|bpp=24" "size=1024,1|wb=4096|pl=1|bpp=32"
                "size=16,8|wb=48|pl=1|bpp=24" "size=16,8|wb=64|pl=1|bpp=32"
                "|bpp=24|comp=0|img=96" "|bpp=32|comp=0|img=128"
                "|bpp=24|lines=" "|bpp=32|lines="
                "f=d01b|top=0x0003FE11" "f=d01b|top=0x0000FF01"
                "f=d01t|top=0x0003FE11|bottom=0x0003FE11" "f=d01t|top=0x0003FE11|bottom=0x0000FF01"
                "=0x0027F2D1" "=0x0000FF01" "=0x000CFB41" "=0x0000FF01"
                "=0x00A8A040" "=0x00000000" "=0x00F6000C" "=0x00000000"
                "=0x00D80180" "=0x00000000"
                "crc=0xE7E6B27A" "crc=0x56F0ACC2" "crc=0x3E587D5F" "crc=0xA1E4C686"
                "crc=0xA3992128" "crc=0x0A28F9BD"
        SKIP "\\|env2?\\|" "\\|getdib\\|f=g32\\|"
        ALSO_CPU 486)

    # Bitmaps again (Q52BMP2): what Q34BMP left open, held where this system
    # does it Windows 95's way. The reference screen had 24 bits a pixel where
    # this one has 32 (hdr0). Left out:
    # - fill1: a solid brush neither black nor white is dithered into a
    #   monochrome bitmap there, thresholded here;
    # - idx4, idx8 "odd": the entry GetDIBits picks for a colour no table
    #   holds (the nearest by distance here, PROVISIONAL);
    # - the ddb phase: bitmaps of 4, 8 and 16 bits a pixel, which Windows 95
    #   would not select into a DC of its 24-bit screen, and a 24-bit one's
    #   pixel half written by SetBitmapBits;
    # - g32: GetDIBits at 32 bits from the reference machine's 24-bit DDB;
    # - planes: a bitmap of four planes;
    # - section: a section over a file mapping (no CreateFileMappingA here);
    # - wdcbmp, syspal, big: a window DC's bitmap, the system palette, and
    #   bitmaps of 2048x1024 and up, larger than this system makes;
    # - shapes: RoundRect (absent);
    # - the 6x7 ellipses, whose span fit is PROVISIONAL (ADR-092).
    forever95_add_w95t_test(Q52BMP2
        "f4566fab582f62b2b57a38b5ba0cbfb686eaeede96e0008c1a961a712ec00a94"
        REPLACE "|bpp=24|comp=0x00000000|img=48|" "|bpp=32|comp=0x00000000|img=60|"
        SKIP "\\|env2?\\|" "\\|fill1\\|" "\\|idx[48]\\|f=odd\\|"
             "\\|(ddb|ddbget|ddbset)\\|" "\\|pxk?\\|f=(04|08|16|24)\\|"
             "\\|g32\\|" "\\|(plbits|plsel)\\|" "\\|px\\|f=planes\\|"
             "\\|(section|secview)\\|" "\\|(wdcbmp|syspal|big)\\|"
             "\\|(shape|pxk?)\\|f=rrect_[hp]\\|"
             "\\|ell\\|f=[mds]6x7\\|"
        ALSO_CPU 486)

    # Colours drawn into monochrome bitmaps (Q100MONO, run 12): a DIB by its
    # colour, summed into a DIB section and weighted into a bitmap of the
    # device's; a DC's pixels by their colour into a section and by the
    # source's background into a device bitmap.
    forever95_add_w95t_test(Q100MONO
        "325c4a39c8988cf52f0a6efa8c4935a3cbb184ae2b4758bceea89c3c84403b66"
        DISK w95t
        SKIP "\\|env2?\\|"
        TIMEOUT 60
        LABELS "gui;gfx")

    # The wallpaper (Q100WALL.EXE, run 12): files set in memory, a missing
    # one, "", "(None)", uiParam and SPIF_SENDWININICHANGE alone, and
    # PaintDesktop into a window and into memory DCs (Q100WALL); TileWallpaper
    # with no value, in WIN.INI and in the registry, Paint's own sequence and
    # what SPIF_UPDATEINIFILE writes (Q100WINI); a file that is no bitmap,
    # OS/2's header, RLE4 and RLE8 (Q100WBAD). Each starts from WIN.INI's and
    # the Desktop key's values as the reference machine held them. Masked:
    # the tenths of a second each case starts at, and the whole screen's
    # pictures, which showed Program Manager.
    foreach(wall IN ITEMS Q100WALL Q100WINI Q100WBAD)
        forever95_add_w95t_test(${wall}
            "0abbca187f6e1071ef1e753a417200e3172bad0e989ca387b113856b09fd4f81"
            DISK w95t_wallpaper
            REGISTRY "${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t_wallpaper_reg.txt"
            SKIP "\\|env2?\\|"
            MASK "(\\|case\\|c=[a-z0-9_]+\\|ds=)[0-9]+" "\\1*"
                 "(\\|shot\\|f=DK1[56]\\|)file=[01]\\|crc=0x[0-9A-F]+" "\\1*"
            TIMEOUT 120
            LABELS "gui;gfx")
    endforeach()

    # Edits over their parent's colours (Q100EDIT, run 12): the hollow brush
    # with transparent and opaque text, single and multi-line, after a
    # shorter text and a typed key; WM_PAINT into a memory DC; the colour
    # messages and the grey text of disabled and read-only boxes, in a window
    # and a dialog, and EnableWindow's repaint. Replaced in the committed
    # build: the pixel counts the text enters, since the stand-in for MS Sans
    # Serif draws "Text" with one pixel more than Windows 95's face, its two
    # lines with three more.
    set(q100edit_faces)
    if(NOT FOREVER95_WIN95_FONTS)
        set(q100edit_faces
            "|pix|w=s1|at=show|te=3655|ye=1231|wh=0|ma=130|bk=504|bt=0|ot=0|tx=0,0,230,24"
            "|pix|w=s1|at=show|te=3653|ye=1232|wh=0|ma=131|bk=504|bt=0|ot=0|tx=0,0,230,24"
            "|pix|w=m1|at=show|te=6998|ye=2364|wh=0|ma=214|bk=544|bt=0|ot=0|tx=0,0,230,44"
            "|pix|w=m1|at=show|te=6993|ye=2366|wh=0|ma=217|bk=544|bt=0|ot=0|tx=0,0,230,44"
            "|pix|w=s2|at=show|te=3255|ye=1072|wh=559|ma=130|bk=504|bt=0|ot=0|tx=0,0,230,24"
            "|pix|w=s2|at=show|te=3255|ye=1072|wh=558|ma=131|bk=504|bt=0|ot=0|tx=0,0,230,24"
            "|pix|w=m2|at=show|te=2762|ye=938|wh=5662|ma=214|bk=544|bt=0|ot=0|tx=0,0,230,44"
            "|pix|w=m2|at=show|te=2762|ye=938|wh=5659|ma=217|bk=544|bt=0|ot=0|tx=0,0,230,44"
            "|pix|w=s0|at=show|te=0|ye=0|wh=4886|ma=0|bk=634|bt=0|ot=0|tx=0,0,230,24"
            "|pix|w=s0|at=show|te=0|ye=0|wh=4885|ma=0|bk=635|bt=0|ot=0|tx=0,0,230,24"
            "|pix|w=m0|at=show|te=0|ye=0|wh=9362|ma=0|bk=758|bt=0|ot=0|tx=0,0,230,44"
            "|pix|w=m0|at=show|te=0|ye=0|wh=9359|ma=0|bk=761|bt=0|ot=0|tx=0,0,230,44"
            "|pix|w=s3|at=show|te=0|ye=0|wh=0|ma=0|bk=504|bt=4886|ot=130|tx=0,0,230,24"
            "|pix|w=s3|at=show|te=0|ye=0|wh=0|ma=0|bk=504|bt=4885|ot=131|tx=0,0,230,24"
            "|pix|w=m3|at=show|te=0|ye=0|wh=0|ma=0|bk=544|bt=9362|ot=214|tx=0,0,230,44"
            "|pix|w=m3|at=show|te=0|ye=0|wh=0|ma=0|bk=544|bt=9359|ot=217|tx=0,0,230,44"
            "|pix|w=s4|at=show|te=0|ye=0|wh=0|ma=0|bk=634|bt=4886|ot=0|tx=0,0,230,24"
            "|pix|w=s4|at=show|te=0|ye=0|wh=0|ma=0|bk=635|bt=4885|ot=0|tx=0,0,230,24"
            "|pix|w=m4|at=show|te=0|ye=0|wh=0|ma=0|bk=758|bt=9362|ot=0|tx=0,0,230,44"
            "|pix|w=m4|at=show|te=0|ye=0|wh=0|ma=0|bk=761|bt=9359|ot=0|tx=0,0,230,44"
            "|pix|w=s1|at=retext|te=3655|ye=1231|wh=0|ma=130|bk=504|bt=0|ot=0|tx=0,0,230,24"
            "|pix|w=s1|at=retext|te=3653|ye=1232|wh=0|ma=131|bk=504|bt=0|ot=0|tx=0,0,230,24"
            "|pix|w=m1|at=retext|te=6998|ye=2364|wh=0|ma=214|bk=544|bt=0|ot=0|tx=0,0,230,44"
            "|pix|w=m1|at=retext|te=6993|ye=2366|wh=0|ma=217|bk=544|bt=0|ot=0|tx=0,0,230,44"
            "|pix|w=s2|at=retext|te=3255|ye=1072|wh=559|ma=130|bk=504|bt=0|ot=0|tx=0,0,230,24"
            "|pix|w=s2|at=retext|te=3255|ye=1072|wh=558|ma=131|bk=504|bt=0|ot=0|tx=0,0,230,24"
            "|pix|w=m2|at=retext|te=2762|ye=938|wh=5753|ma=123|bk=544|bt=0|ot=0|tx=0,0,230,44"
            "|pix|w=m2|at=retext|te=2762|ye=938|wh=5752|ma=124|bk=544|bt=0|ot=0|tx=0,0,230,44"
            "|pix|w=s1|at=typed|te=3652|ye=1228|wh=0|ma=136|bk=504|bt=0|ot=0|tx=0,0,230,24"
            "|pix|w=s1|at=typed|te=3650|ye=1229|wh=0|ma=137|bk=504|bt=0|ot=0|tx=0,0,230,24"
            "|pix|w=m1|at=typed|te=6995|ye=2361|wh=0|ma=220|bk=544|bt=0|ot=0|tx=0,0,230,44"
            "|pix|w=m1|at=typed|te=6990|ye=2363|wh=0|ma=223|bk=544|bt=0|ot=0|tx=0,0,230,44"
            "|mem|w=s0|owed=1|upd=0,0,230,24|lim=8880|wht=4886|mar=0|blk=634|oth=0"
            "|mem|w=s0|owed=1|upd=0,0,230,24|lim=8880|wht=4885|mar=0|blk=635|oth=0"
            "|mem|w=m0|owed=1|upd=0,0,230,44|lim=7980|wht=5662|mar=0|blk=758|oth=0"
            "|mem|w=m0|owed=1|upd=0,0,230,44|lim=7980|wht=5659|mar=0|blk=761|oth=0"
            "|pix|w=s3|at=enable|te=0|ye=0|wh=4886|ma=0|bk=634|bt=0|ot=0|tx=0,0,230,24"
            "|pix|w=s3|at=enable|te=0|ye=0|wh=4885|ma=0|bk=635|bt=0|ot=0|tx=0,0,230,24"
            "|pix|w=s3|at=disable|te=0|ye=0|wh=0|ma=0|bk=504|bt=4886|ot=130|tx=0,0,230,24"
            "|pix|w=s3|at=disable|te=0|ye=0|wh=0|ma=0|bk=504|bt=4885|ot=131|tx=0,0,230,24")
    endif()
    forever95_add_w95t_test(Q100EDIT
        "e9debfb0ed59e0dc4d3dfcc7c6d3b4b7e51afbc0167fecb825d3d687d145b6fd"
        DISK w95t
        SKIP "\\|env2?\\|"
        REPLACE ${q100edit_faces}
        TIMEOUT 60
        LABELS "gui;gfx")

    # DoDragDrop within one process (Q100DRAG, run 12), through our OLE32
    # from C:\WINDOWS\SYSTEM, where the probe's LoadLibraryA finds it as it
    # found Windows 95's (ADR-258): the rounds of QueryContinueDrag,
    # GiveFeedback, DragEnter, DragOver, DragLeave and Drop over two targets,
    # a child answering S_FALSE and windows with none, the poll while nothing
    # moves, Escape heeded and ignored, the keys, a failing Drop, WM_QUIT and
    # a target revoked in its own DragOver. Left out: the questions Windows
    # 95 asks the data object before the first round, which marshal it for
    # targets in other processes where ours stays in one, and so the rounds'
    # numbers, one more there. Replaced: the clock the probe times with,
    # WINMM's on the reference machine, which ours lacks, and OLE32's seven
    # cursors, which ours stands in for with the system's (STAND-IN), as the
    # cursor each round shows is masked. Masked too: how often the poll
    # asked, and whether and how often a round repeated, which its timing
    # decides; the times; the references the data object kept.
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/disks/w95t_ole.txt"
        "include ${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t_windows.txt\n"
        "file WINDOWS\\SYSTEM\\OLE32.DLL ${FOREVER95_OLE32_LIBRARY}\n")
    forever95_build_disk(
        NAME w95t_ole
        MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/disks/w95t_ole.txt"
        FILES "${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t_windows.txt"
              "${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t_rev.txt"
              "${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t_standin.txt"
              "${FOREVER95_OLE32_LIBRARY}"
        OUT_VARIABLE w95t_ole_disk)
    forever95_add_w95t_test(Q100DRAG
        "3a4c9b4b2b97e7f973da5bb716285df47ba1cc848f5b8739bdda280c50acdbaf"
        DISK w95t_ole
        SKIP "\\|env2?\\|" "\\|ev\\|r=0\\|k=[ieq]\\|"
        REPLACE "Q100DRAG|bind|found=7|miss=0|first=-" "Q100DRAG|bind|found=6|miss=1|first=timeGetTime"
                "Q100DRAG|clk|src=mm" "Q100DRAG|clk|src=tick"
                "Q100DRAG|curs|ole=1|n=7|no=1" "Q100DRAG|curs|ole=0|n=0|no=1"
        MASK "(\\|ev\\|r=)[0-9]+" "\\1*"
             "(\\|cur=[a-z0-9]+)\\|rep=[0-9]+" "\\1"
             "(\\|cur=)[a-z0-9]+" "\\1*"
             "(\\|drag\\|c=[a-z0-9]+\\|.*\\|el=)[0-9]+" "\\1*"
             "(\\|data=)[0-9]+" "\\1*"
             "(\\|time\\|p=[a-z0-9]+\\|el=)[0-9]+" "\\1*"
             "(\\|sum\\|c=[a-z0-9]+\\|q=)[0-9]+(\\|f=)[0-9]+(\\|e=[0-9]+\\|o=)[0-9]+(\\|l=[0-9]+\\|d=[0-9]+\\|g=[0-9]+\\|i=)[0-9]+(\\|ev=)[0-9]+"
             "\\1*\\2*\\3*\\4*\\5*"
             "(\\|poll\\|c=[a-z0-9]+\\|over=[a-z0-9]+\\|span=)[0-9]+\\|n=[0-9]+\\|min=[0-9]+\\|max=[0-9]+"
             "\\1*|n=*|min=*|max=*"
        TIMEOUT 120
        LABELS "gui;ole")

    # Named objects made and opened (Q100SYNC /sync, run 12): Create on a
    # name an object of its own type or another has, and "" twice; the Open
    # calls, OpenEventA's among them, on a name missing, in another case, of
    # another type, NULL and "", and with access 0. Held up to the names'
    # lengths: the rest is KERNEL32's own to settle (run 12's part K).
    # Replaced: the clock the probe times with, WINMM's on the reference
    # machine, which ours lacks.
    forever95_add_w95t_test(Q100SYNC
        "83c74ff2799799b0343b9d0fb008b196bac5b3f687d45404662f1ad0e878825c"
        UNTIL_LINE "Q100SYNC|len|"
        SKIP "\\|env2?\\|"
        REPLACE "Q100SYNC|clk|src=mm" "Q100SYNC|clk|src=tick"
        TIMEOUT 60
        LABELS win32)

    # The desktop's labels over a wallpaper (Q100WLAB, run 12, under
    # Explorer on copy B): My Computer's label a box of the desktop's colour
    # with white text over a screen-sized wallpaper, inside its dotted focus
    # rectangle, the wallpaper all round and the icon drawn over it, and the
    # desktop drawn again at once after a set made with no notice. Under
    # SHELL.EXE, on copy B's disk with WIN.INI's and the Desktop key's values
    # as the reference held them. Masked: the tenths of a second each case
    # starts at, the pictures' CRCs. Replaced without Windows 95's pictures:
    # the label's glyphs in our font and the icon, which is our own. Replaced
    # in every build: the ring round the icon, whose top rows lie above the
    # screen, 13 of its pixels read otherwise here (not understood).
    set(q100wlab_art
        "|c=icon|k=ring|bg=27|wh=4|wp=333|ot=176"
        "|c=icon|k=ring|bg=27|wh=0|wp=324|ot=189")
    if(NOT FOREVER95_WIN95_ASSETS)
        list(APPEND q100wlab_art
            "|k=in|bg=754|wh=157|wp=0|ot=79|"
            "|k=in|bg=751|wh=160|wp=0|ot=79|"
            "|y=5|x=0|r0=me0TTWTTTTTWTTTTTTTTTTWT|r1=TTTWTTTTTTTTTTTTTTTTTTTT|r2=TTTTTTTWTTTTTTTTTTTTme"
            "|y=5|x=0|r0=me0TTWWTTTWWTTTTTTTTTTWT|r1=TTTWTTTTTTTTTTTTTTTTTTTT|r2=TTTTTTTWTTTTTTTTTTTTme"
            "|y=7|x=0|r0=me0TTWWTTTWWTTWTTWTTTTWT|r1=TTTTTTWWWTTWWWTWWTTWWWWT|r2=TWTTTWTWWTTWWWTTWWTTme"
            "|y=7|x=0|r0=me0TTWTWTWTWTTWTTWTTTTWT|r1=TTTTTTWWWTTWWWTWWTTWWWWT|r2=TWTTTWTWWTTWWWTTWWTTme"
            "|y=9|x=0|r0=me0TTWTWTWTWTTWTTWTTTTWT|r1=TTTTTWTTTWTWTTWTTWTWTTTW|r2=TWTTTWTWTTWWWWWTWTTTme"
            "|y=9|x=0|r0=me0TTWTTWTTWTTWTTWTTTTWT|r1=TTTTTWTTTWTWTTWTTWTWTTTW|r2=TWTTTWTWTTWWWWWTWTTTme"
            "|y=11|x=0|r0=me0TTWTTWTTWTTTWWTTTTTWT|r1=TTTWTWTTTWTWTTWTTWTWTTTW|r2=TWTTWWTWTTWTTTWTWTTTme"
            "|y=11|x=0|r0=me0TTWTTTTTWTTWTTWTTTTWT|r1=TTTWTWTTTWTWTTWTTWTWTTTW|r2=TWTTWWTWTTWTTTWTWTTTme"
            "|y=12|x=0|r0=byTTTWTTTTTWTTTWTTTTTTTW|r1=WWWTTTWWWTTWTTWTTWTWWWWT|r2=TTWWTWTTWTTWWWTTWTT0by"
            "|y=12|x=0|r0=byTTTWTTTTTWTTTWWWTTTTTW|r1=WWWTTTWWWTTWTTWTTWTWWWWT|r2=TTWWTWTTWTTWWWTTWTT0by"
            "|y=13|x=0|r0=me0TTTTTTTTTTTTWTTTTTTTT|r1=TTTTTTTTTTTTTTTTTTTWTTTT|r2=TTTTTTTTTTTTTTTTTTTTme"
            "|y=13|x=0|r0=me0TTTTTTTTTTTTTTWTTTTTT|r1=TTTTTTTTTTTTTTTTTTTWTTTT|r2=TTTTTTTTTTTTTTTTTTTTme"
            "|y=14|x=0|r0=byTTTTTTTTTTTWWTTTTTTTTT|r1=TTTTTTTTTTTTTTTTTTTWTTTT|r2=TTTTTTTTTTTTTTTTTTT0by"
            "|y=14|x=0|r0=byTTTTTTTTTTTTWWWTTTTTTT|r1=TTTTTTTTTTTTTTTTTTTWTTTT|r2=TTTTTTTTTTTTTTTTTTT0by"
            "|c=icon|k=in|bg=46|wh=143|wp=956|ot=583|"
            "|c=icon|k=in|bg=109|wh=82|wp=1116|ot=421|")
    endif()
    forever95_add_w95t_test(Q100WLAB
        "0abbca187f6e1071ef1e753a417200e3172bad0e989ca387b113856b09fd4f81"
        SHELL
        DISK w95t_shell_wallpaper
        REGISTRY "${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t_wallpaper_reg.txt"
        REPLACE ${q100wlab_art}
        SKIP "\\|env2?\\|"
        MASK "(\\|case\\|c=[a-z0-9_]+\\|ds=)[0-9]+" "\\1*"
             "(crc=)0x[0-9A-F]+" "\\1*"
             "(\\|file=)[01]" "\\1*"
        TIMEOUT 120
        LABELS "gui;gfx")

    # Regions, clipping, DC state, update regions, GetDCEx and WM_NCPAINT's
    # region (Q36RGN, ADR-147, ADR-148). Window regions are not built here:
    # the probe finds no SetWindowRgn through GetProcAddress, says so and
    # leaves its winrgn phase out, so the reference's lines for that phase
    # are skipped.
    forever95_add_w95t_test(Q36RGN
        "95afdc9c803ed9c9c764fdbf5e719c9eacff81c748c0289a4314ba4f2d29063f"
        REPLACE "|fn|set=1|get=1" "|fn|set=0|get=0"
        SKIP "\\|env2?\\|" "\\|(setrgn|hit)\\|" "\\|(rgn|rects|px)\\|f=winrgn\\|"
        ALSO_CPU 486)

    # Windows 95's structured exception handling (Q100SEH, run 12), held
    # whole, each case in a child of its own (ADR-263, ADR-265): RaiseException's
    # record and CONTEXT, the dispatch's order, flags and answers, RtlUnwind,
    # the frames refused, the faults, the base frame and the top-level filter.
    # The faults are each child's own: four page faults (two of them stacks
    # run out by a refused frame raised over and over, roles 11 and 23), a
    # division by zero, INT 3 and UD2, and two filters that end their
    # children. Stack addresses and the registers RtlUnwind leaves are masked.
    forever95_add_w95t_test(Q100SEH
        "c5c81d7ff6e102830e9646349216507d114387e0c9b2b3716435ee5e7a517975"
        TIMEOUT 60
        FAULTS "vector=0E" "vector=0E" "vector=0E" "vector=0E" "vector=00" "error=0000001A"
               "vector=06" "raised code=E0001060" "raised code=E0001060"
        MASK "\\|esi=0x[0-9A-F]+\\|edi=[^|]+" "|esi=S|edi=D"
             "\\|ebp=0x[0-9A-F]+" "|ebp=B"
             "\\|ctx2\\|eax=0x[0-9A-F]+" "|ctx2|eax=A"
        SKIP "\\|env2?\\|" "\\|mouse\\|")

    # What a big DLL asks of the system (Q42SYS, C1): the registry, file
    # mappings, critical sections, Interlocked, atoms, the DBCS and locale
    # calls and the pointer checks, held line for line, its three cases in
    # child processes included (T1). The third child calls DebugBreak, which
    # Windows 95 ended silently with 0xFFFFFFFF, the fault box off; here the
    # kernel reports that one fault, INT 3's. Windows 95 answered
    # FlushViewOfFile and UnmapViewOfFile with pointers of its own, where TRUE
    # is answered here, and placed the mapping at an address of its own.
    forever95_add_w95t_test(Q42SYS
        "4e4302f0831d772a9a4f3521f742b9dc0e80ae325723eb4b43fed776e2fcdbcd"
        FAULTS "error=0000001A"
        REPLACE "|f=flush|r=-2124377032|" "|f=flush|r=1|"
                "|f=unmap2|r=-2124377032|" "|f=unmap2|r=1|"
                "|f=unmap2_again|r=-2124379508|" "|f=unmap2_again|r=1|"
        MASK "\\|low=0x[0-9A-F]+\\|" "|low=X|"
        SKIP "\\|env2?\\|" "\\|mouse\\|")

    # The rest of the registry (Q58REG, C1): one handle shared by every open
    # of a key, the predefined keys, enumeration, flushing, the Windows 3.1
    # calls and multiple values, held line for line, its six child processes
    # included (T1): a child uses its parent's key, and what a child leaves
    # open stays counted after it ends. A child's standard handles are this
    # kernel's table's first three values, where TSTRUN's capture file gave
    # 8, 7 and 7. Handles are this registry's own values, and what only the
    # reference machine's registry held (327 classes, one value in its
    # configuration) is not here.
    forever95_add_w95t_test(Q58REG
        "25534d2f39194a346a0f01165712a8e17a3c21019a0fd0fe853685409f5c9100"
        REPLACE "|f=hkcr|r=0|err=61453|sub=327|val=0" "|f=hkcr|r=0|err=61453|sub=20|val=0"
                "|f=hkcr|msub=51|" "|f=hkcr|msub=14|"
                "|f=lm_classes|r=0|err=61453|sub=327|val=0"
                "|f=lm_classes|r=0|err=61453|sub=20|val=0"
                "|f=lm_classes|msub=51|" "|f=lm_classes|msub=14|"
                "|f=hkcc|r=0|err=61453|sub=3|val=1" "|f=hkcc|r=0|err=61453|sub=3|val=0"
                "|f=hkcc|msub=8|mcls=0|mname=12|mdata=4" "|f=hkcc|msub=8|mcls=0|mname=0|mdata=0"
                "|std|in=0x00000008|out=0x00000007|err=0x00000007|"
                "|std|in=0x00000104|out=0x00000108|err=0x0000010C|"
        MASK "\\|h=0x[0-9A-F]+" "|h=H" "\\|d=-?[0-9]+" "|d=D" "\\|ptr=0x[0-9A-F]+" "|ptr=P"
        SKIP "\\|env2?\\|" "\\|mouse\\|")

    # Icons and cursors (Q37ICON, ADR-149, ADR-150): the system's, a
    # program's loaded at sizes and depths, copied, made, destroyed and
    # drawn, a class's small icon in its caption, and the cursor over every
    # part of a window. Held whole but for these: GetIconInfo's colour bitmaps
    # and LoadImageA's bitmaps are at this screen's depth, 32, where the
    # reference's was 24; LR_LOADFROMFILE finds no file here; and LoadImageA's
    # colour resizes that are not a whole number of times smaller (li_24,
    # li_48, ls_32) blend in a way not yet fitted (PROVISIONAL, gfx_icon_resize),
    # so their colours and the pixels read back from li_48 and ls_32 are this
    # kernel's. In the committed tree the system's icons and cursors are my own
    # pictures, so their checksums are mine (the pairs are applied in order,
    # after the depth's); a local build with Windows 95's pictures holds
    # Windows 95's.
    set(q37icon_replace
        "cbpp=24" "cbpp=32" "|bpp=24|crc=" "|bpp=32|crc="
        "|file=set" "|file=null"
        "pick|f=file|ok=1|marker=0x00FF0000|corner=0x00008000|mid=0x00FFFF00|far=0x00008000"
        "pick|f=file|ok=0|marker=0x00008000|corner=0x00008000|mid=0x00008000|far=0x00008000"
        "ccrc=0xFC121A32" "ccrc=0x18BE52F2" "ccrc=0xB69942ED" "ccrc=0xA1FE046B"
        "ccrc=0x275841B7" "ccrc=0x711F4995"
        "marker=0x00FD0400|corner=0x00008000|mid=0x00FEF500|far=0x0077FE86"
        "marker=0x00FE0400|corner=0x00008000|mid=0x00FFF600|far=0x0077FF86"
        "marker=0x00B14A80" "marker=0x00B14B80")
    if(NOT FOREVER95_WIN95_ASSETS)
        list(APPEND q37icon_replace
            "ccrc=0x67F5EC4D" "ccrc=0xE82A43C3"
            "mcrc=0x68DC897A|color=32,32|cbpp=32|ccrc=0x73A1C601"
            "mcrc=0xDB1006F4|color=32,32|cbpp=32|ccrc=0xD8534E8E"
            "mcrc=0xA08D1B95|color=32,32|cbpp=32|ccrc=0xB092C627"
            "mcrc=0x7F320977|color=32,32|cbpp=32|ccrc=0xD3365018"
            "mcrc=0xFCE9C37D|color=32,32|cbpp=32|ccrc=0xDF02396A"
            "mcrc=0xC4FF580F|color=32,32|cbpp=32|ccrc=0x6751524C"
            "mcrc=0xA08D1B95|color=32,32|cbpp=32|ccrc=0x6C38327A"
            "mcrc=0x7F320977|color=32,32|cbpp=32|ccrc=0xDA9592C3"
            "mcrc=0xD2906096|color=32,32|cbpp=32|ccrc=0x3BD59E07"
            "mcrc=0xCFA3A0C1|color=32,32|cbpp=32|ccrc=0x5274B93D"
            "f=arrow|h=set|icon=0|hot=0,0|mask=32,64|mcrc=0x2A0506E3"
            "f=arrow|h=set|icon=0|hot=0,0|mask=32,64|mcrc=0x7AF5CF83"
            "f=ibeam|h=set|icon=0|hot=15,16|mask=32,64|mcrc=0xA7E03D51"
            "f=ibeam|h=set|icon=0|hot=15,16|mask=32,64|mcrc=0x9A8AE0EC"
            "f=wait|h=set|icon=0|hot=16,16|mask=32,64|mcrc=0xF9FAE018"
            "f=wait|h=set|icon=0|hot=16,16|mask=32,64|mcrc=0xD2649613"
            "f=cross|h=set|icon=0|hot=15,16|mask=32,64|mcrc=0xEE0E4F34"
            "f=cross|h=set|icon=0|hot=15,16|mask=32,64|mcrc=0x843AE8B7"
            "f=up|h=set|icon=0|hot=15,6|mask=32,64|mcrc=0x45BD5720"
            "f=up|h=set|icon=0|hot=15,6|mask=32,64|mcrc=0x70B39817"
            "f=sizenwse|h=set|icon=0|hot=16,16|mask=32,64|mcrc=0xF420A5C3"
            "f=sizenwse|h=set|icon=0|hot=16,16|mask=32,64|mcrc=0x97B54BA9"
            "f=sizenesw|h=set|icon=0|hot=16,16|mask=32,64|mcrc=0x27C50322"
            "f=sizenesw|h=set|icon=0|hot=16,16|mask=32,64|mcrc=0xA6932D88"
            "f=sizewe|h=set|icon=0|hot=16,16|mask=32,64|mcrc=0x47F9A84E"
            "f=sizewe|h=set|icon=0|hot=16,16|mask=32,64|mcrc=0x543D6A94"
            "f=sizens|h=set|icon=0|hot=15,16|mask=32,64|mcrc=0xE78051D1"
            "f=sizens|h=set|icon=0|hot=15,16|mask=32,64|mcrc=0x803750D5"
            "f=sizeall|h=set|icon=0|hot=15,16|mask=32,64|mcrc=0xCEC49C07"
            "f=sizeall|h=set|icon=0|hot=15,16|mask=32,64|mcrc=0x01A0ECEA"
            "f=no|h=set|icon=0|hot=15,15|mask=32,64|mcrc=0x09694B06"
            "f=no|h=set|icon=0|hot=15,15|mask=32,64|mcrc=0x45F97DE9"
            "f=appstart|h=set|icon=0|hot=0,0|mask=32,64|mcrc=0xED5D2997"
            "f=appstart|h=set|icon=0|hot=0,0|mask=32,64|mcrc=0xF1E45249"
            "f=help|h=set|icon=0|hot=5,7|mask=32,64|mcrc=0x06176943"
            "f=help|h=set|icon=0|hot=5,7|mask=32,64|mcrc=0x7C20B8A4")
    endif()
    forever95_add_w95t_test(Q37ICON
        "dc093860b3200d9df4f1a0e2f2908ce7ae59eebe8a8801c459fcf834166c325e"
        UNINDEX
        REPLACE ${q37icon_replace}
        SKIP "\\|env2?\\|"
        TIMEOUT 120
        ALSO_CPU 486)

    # Two drives (Q77DRV, ADR-206): D:'s volume answers, a child's directories
    # on each drive, copies and moves between C: and D:, D:'s long names and a
    # disk and directories filled until they refuse, on the W95T disk with the
    # FAT12 D: of Q72FLOP. Its E:, an empty CD-ROM drive, is not built: its
    # lines are left out, the drive missing from the mask, and the probe's
    # line for a machine with none stands in for them (a served drive with
    # nothing mounted holds those rules, fs.unmounted). Masked: the phases'
    # milliseconds, and whether a copy made a moment after its source has the
    # same creation time, as here, where a stamp holds no part of a second.
    forever95_add_w95t_test(Q77DRV
        "1039403f6417e0464547394cff649b3251f32e7b351072afd5fbfaae17c4832b"
        DISK w95t
        SLAVE_DRIVE flop
        TIMEOUT 120
        DROP_SPANS "\\|ans\\|f=vi_none\\|" "\\|pfull\\|s=start\\|"
        REPLACE "|drive|at=D:|cd=E:" "|drive|at=D:|cd=-"
                "|drivesm|mask=0x0000001C" "|drivesm|mask=0x0000000C"
                "|cdvol|r=0|err=21|label=-|fs=-|ser=set|max=61166|flags=0x0000EEEE" "|cd|present=0"
        MASK "(\\|tm\\|p=[a-z]+\\|ms=)[0-9]+$" "\\1*"
             "(\\|timem\\|ms=)[0-9]+$" "\\1*"
             "(\\|cmp\\|f=(cp_dc|mv_dc)\\|ok=1\\|c=)(same|diff)\\|" "\\1*|"
        LABELS win32)

    # ShellExecuteA as Q79SHEX measured it (ADR-190): a program started with its
    # path in quotes and its parameters whole, a long line, its directories,
    # a bare name looked for where the call looks, the failures and the last
    # error each leaves, and documents opened by their class's command, on the
    # W95T disk with Q79GUI.EXE, the twin it starts, beside it. Masked: the
    # value a start answers, above 32 (42 there, 9815 and 9807 in its first
    # try, 33 here).
    forever95_add_w95t_test(Q79SHEX
        "4b777c146a954aff654c2c12d2cd33d9ef5309c48ce345dad3cd2fcaadbb261d"
        DISK w95t
        LIBRARIES Q79GUI.EXE "6b256873a4f415a6200799adce3dbcfeb5d91637082d918587eb5a5ff23cff82"
        TIMEOUT 90
        MASK "(\\|sxm\\|c=[a-z_]+\\|v=)[0-9]+$" "\\1started"
        LABELS win32)

    # A program's windows read and written from another process (Q63WIN, run 6c),
    # held for its serve phase line for line: a message of its own sent to the
    # other's window, answered there with InSendMessage TRUE, and WM_GETTEXT,
    # WM_GETTEXTLENGTH and WM_SETTEXT carried across (ADR-202). The rest differs
    # by rules other groups settle:
    # - a GUI child's first window takes STARTUPINFO's show and place and Windows
    #   95's default cascade there (T11), ours 0,0 and shown normal;
    # - CreateProcessA left the last error 0 for these children on Windows 95,
    #   where ours keeps it (ADR-168's open point);
    # - GetWindowRect and GetClientRect answer a value of no meaning there,
    #   ours TRUE and the bottom (Q08SCOPE);
    # - our single-line edit keeps its text as the window's own (ADR-097), so
    #   another process reads the text set after it was made, where on Windows
    #   95 it reads the one the box was made with.
    forever95_add_w95t_test(Q63WIN
        "24a163b8638d50770fff8632dfb36435dfef6ae4e8d99b5a69734c42b034d5e5"
        LIBRARIES
            Q63GUI.EXE "15502fee47f4e48bfabc5b4539a94c3a5e82628dc44e148ad9fac4464d4c510a"
            Q63INIT.EXE "83fd4c6a12f8633863ade3d8a0ac746cf5502b0b5c56a590c32c3a72932e77d2"
            Q63DLL.DLL "6df4ef678fda2ca2f6f4e5bcc4cd9137dee354cbd0098610218a72956e746325"
        REPLACE "|c_made|r=44,44,524,386|" "|c_made|r=0,0,480,342|"
                "|c_show1|r=-4,-4,644,484|vis=1|icon=0|zoom=1" "|c_show1|r=0,0,480,342|vis=1|icon=0|zoom=0"
                "|c_show2|r=44,44,524,386|" "|c_show2|r=0,0,480,342|"
                "|c_made|r=100,120,400,320|" "|c_made|r=0,0,480,342|"
                "|c_show1|r=160,456,320,480|vis=1|icon=1|" "|c_show1|r=0,0,480,342|vis=1|icon=0|"
                "|c_show2|r=100,120,400,320|" "|c_show2|r=0,0,480,342|"
                "|c_made|r=88,88,568,430|" "|c_made|r=0,0,480,342|"
                "|c_show1|r=88,88,568,430|" "|c_show1|r=0,0,480,342|"
                "|c_show2|r=88,88,568,430|" "|c_show2|r=0,0,480,342|"
                "|ended|case=maximized|err=0|" "|ended|case=maximized|err=kept|"
                "|ended|case=minimized|err=0|" "|ended|case=minimized|err=kept|"
                "|ended|case=plain|err=0|" "|ended|case=plain|err=kept|"
                "|ended|case=explicit|err=0|" "|ended|case=explicit|err=kept|"
                "|ended|case=serve|err=0|" "|ended|case=serve|err=kept|"
                "|rect|r=0x000000C9|rc=0,0,100,200|client_r=0x000000C9"
                "|rect|r=0x00000001|rc=0,0,100,200|client_r=0x000000C8"
                "|rect|r=0x0000003D|rc=10,20,30,60|client_r=0x00000029"
                "|rect|r=0x00000001|rc=10,20,30,60|client_r=0x00000028"
                "|rect|r=0x000001E1|rc=0,0,640,480|client_r=0x000001E1"
                "|rect|r=0x00000001|rc=0,0,640,480|client_r=0x000001E0"
                "|rect|r=0x000003E3|rc=-5,-5,50,995|client_r=0x000003E9"
                "|rect|r=0x00000001|rc=-5,-5,50,995|client_r=0x000003E8"
                "|wtext|w=edit_set|r=9|t=Edit made|len=9|" "|wtext|w=edit_set|r=10|t=Edit later|len=10|"
        LABELS gui process
        TIMEOUT 60)

    # The USER32 calls Windows 95's COMCTL32 imports (Q43USER): key names and
    # states, notices, SetParent three ways, TrackPopupMenu, DrawTextExA,
    # GrayStringA, a message filter and AdjustWindowRectEx. The reference
    # session had pressed keys before the probe ran: Ctrl and A were toggled,
    # Shift and A pressed since GetAsyncKeyState last asked, and the left
    # button's toggle and its async low bit depend on what clicked last. Its
    # menu handle is Windows 95's own. The text DrawTextExA drew is Wine's
    # System font in the committed tree.
    set(q43user_skip "\\|env2?\\|" "\\|mouse\\|")
    if(NOT FOREVER95_WIN95_FONTS)
        list(APPEND q43user_skip "\\|ink\\|f=dtx\\|")
    endif()
    forever95_add_w95t_test(Q43USER
        "68dc77b5b9b3c3ed1dafb157e198425ff92ca9e4dafc5a749490eff638b208ba"
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
                "0x00000338" "0x00002001"
                "|ctrl=1|" "|ctrl=0|" "|a=1|" "|a=0|"
                "|when=rest|ks_shift=0x00000000|as_shift=0x00000001|"
                "|when=rest|ks_shift=0x00000000|as_shift=0x00000000|"
                "|f=as_a|r=1" "|f=as_a|r=0"
        MASK "\\|lbtn=(0|1)$" "|lbtn=X" "\\|lbtn=12[89]$" "|lbtn=Y"
             "as_lbtn=0x0000800[01]" "as_lbtn=Z"
        SKIP ${q43user_skip}
        ALSO_CPU 486
        TIMEOUT 60)

    # Windows 95's own COMCTL32 4.70, loaded unchanged (ADR-165, ADR-166), and
    # its progress bars, status bars, trackbars, up-down controls and hot key
    # (Q48CCA), held line for line where a local copy of the DLL is. Replaced:
    # the reference machine's console (after=) and the thread ACTIVATEAPP
    # names, and the menus' handles, which are Windows 95's own as ours are
    # this kernel's. Masked: MenuHelp's lParam, an address on COMCTL32's stack;
    # the menu popup the menu loop's WM_ENTERIDLE names; the fields Windows 95
    # left as its stack had them, a status bar's DRAWITEMSTRUCT type, action
    # and state and a trackbar's custom-draw rectangle at its prepaint stage;
    # and every value a held arrow's repeats decide: Windows 95's timers step
    # by 55 ms and ours by 10 ms, so the arrow repeats 25 times there and 26
    # here, and each later position is one acceleration step on (the only
    # positions in the hundreds). In the committed tree the text's pixels are
    # Wine's fonts; a local build with Windows 95's fonts holds them.
    set(q48cca_skip "\\|env2?\\|" "\\|mouse\\|")
    if(NOT FOREVER95_WIN95_FONTS)
        list(APPEND q48cca_skip "\\|ink\\|")
    endif()
    forever95_add_w95t_test(Q48CCA
        "a21f84288803f45f67169aaaabf88b6f876d631285a5c2a3c9b003a1fc4d3524"
        LOCAL_LIBRARIES "sys/COMCTL32.DLL"
                        "414ad041beda71f38aadf843b18e994d2a5c1f18d606be4a40c893f971896dca"
        LABELS comctl32
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
                "INITMENU|p|w=0x0000033C" "INITMENU|p|w=0x00002001"
                "w=0x00900000|l=0x0000033C" "w=0x00900000|l=0x00002001"
                "INITMENUPOPUP|p|w=0x00000340" "INITMENUPOPUP|p|w=0x00002005"
                "|l=0x00000340" "|l=0x00002005"
        MASK "(\\|USER\\+001\\|sb\\|w=0x000001FF\\|l=)0x[0-9A-F]+" "\\1*"
             "(\\|ENTERIDLE\\|p\\|w=0x00000002\\|l=)0x[0-9A-F]+" "\\1*"
             "(\\|di\\|)t=[0-9]+(\\|id=301\\|item=1\\|)act=0x[0-9A-F]+\\|st=0x[0-9A-F]+"
             "\\1t=*\\2act=*|st=*"
             "(\\|cd2\\|rc=)-?[0-9]+,-?[0-9]+,-?[0-9]+,-?[0-9]+" "\\1*"
             "(\\|held\\|deltas=)[0-9]+" "\\1*"
             "(\\|VSCROLL\\|p\\|code=[48]\\|pos=)1[0-9][0-9]" "\\1*"
             "(\\|SETTEXT\\|ed\\|text=)1[0-9][0-9]" "\\1*"
             "(\\|ud\\|pos=)1[0-9][0-9]" "\\1*"
             "(\\|buddy\\|when=(held|keys)\\|pos=)0x000000[0-9A-F][0-9A-F]\\|t=1[0-9][0-9]"
             "\\1*|t=*"
        SKIP ${q48cca_skip}
        TIMEOUT 60)

    # What COMCTL32 4.70 leaves in its notices as its stack had it, which the
    # probes of its tree and list views mask (Q81CCE, Q51CCD): a tree
    # notice's action, drag point and items' handles, an item's state and
    # value where its mask does not name them (TVIF_STATE, TVIF_PARAM), and a
    # list notice's point. And what its tree's tooltip asks, which they leave
    # out: its timer brings it in another phase here (Windows 95's timers step
    # by 55 ms, ours by 10), so the tooltip's WindowFromPoint's hit tests, the
    # tree's TTN_NEEDTEXT relayed, and the notices' answers.
    set(cc470_notice_masks
        "(\\|tv\\|)act=[0-9]+\\|pt=-?[0-9]+,-?[0-9]+\\|oi=(set|null)\\|ni=(set|null)"
        "\\1act=*|pt=*|oi=*|ni=*"
        "(\\|tv2\\|om=0x000000[0-9A-F][0-7]\\|)ost=0x[0-9A-F]+" "\\1ost=*"
        "(\\|tv2\\|om=0x000000[0-9A-F][0-38-9AB]\\|ost=[^|]+\\|)ol=0x[0-9A-F]+" "\\1ol=*"
        "(\\|nm=0x000000[0-9A-F][0-7]\\|)nst=0x[0-9A-F]+" "\\1nst=*"
        "(\\|nm=0x000000[0-9A-F][0-38-9AB]\\|nst=[^|]+\\|)nl=0x[0-9A-F]+" "\\1nl=*"
        "(\\|lv2\\|pt=)-?[0-9]+,-?[0-9]+" "\\1*")
    set(cc470_tip_skip "\\|D\\|NCHITTEST\\|" "\\|R\\|NCHITTEST\\|" "\\|D\\|004E\\|tv\\|w=tv\\|"
        "\\|R\\|004E\\|r=0x00000000$")

    # COMCTL32's tree and list views in the shapes REGEDIT makes them (Q81CCE),
    # with Windows 95's own COMCTL32 where a local copy is, held in order with
    # the messages' indexes left out. Left out: the tooltip's lines (above);
    # how long it ran; in the committed tree, the pixels' checksums, Wine's
    # fonts here. Replaced: the reference machine's console and the thread
    # ACTIVATEAPP names, as for Q48CCA; the frame the list view owes after
    # LVM_DELETEALLITEMS, whole there and by region here (PROVISIONAL: not
    # understood). Masked: the notices' leftovers (above); the pixels of the
    # list's rows 0 and 2 (PROVISIONAL: COMCTL32's image list drawn through
    # this GDI, as Q49CCB shows).
    set(q81cce_masks ${cc470_notice_masks} "(\\|pxc\\|f=lr[02]\\|.*\\|crc=)0x[0-9A-F]+" "\\1*")
    set(q81cce_skip "\\|env2?\\|" "\\|mouse\\|" "\\|time\\|" ${cc470_tip_skip}
        "\\|nm\\|from=tt\\|")
    if(NOT FOREVER95_WIN95_FONTS)
        list(APPEND q81cce_skip "\\|ink\\|" "\\|pxc\\|")
    endif()
    forever95_add_w95t_test(Q81CCE
        "1f6450e98c53e09c16f31b7d2dbd4f92400dc8c8e512ada03382b87fb4cec240"
        LOCAL_LIBRARIES "sys/COMCTL32.DLL"
                        "414ad041beda71f38aadf843b18e994d2a5c1f18d606be4a40c893f971896dca"
        LABELS comctl32
        UNINDEX
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
                "|lv_delall|S|NCPAINT|lv|w=1" "|lv_delall|S|NCPAINT|lv|rgn=set"
        MASK ${q81cce_masks}
        SKIP ${q81cce_skip}
        TIMEOUT 120)

    # COMCTL32's list and tree views (Q51CCD): their notices, keys, label
    # edits, drags, custom draw and pixels, with Windows 95's own COMCTL32
    # where a local copy is, held in order with the messages' indexes left
    # out. Left out: the tooltip's lines, as for Q81CCE, its window unnamed
    # here; how long it ran; in the committed tree, the ink, Wine's fonts
    # here. Replaced: the reference machine's console and the thread
    # ACTIVATEAPP names, as for Q48CCA; the frame a view owes, whole or by
    # region, where the two differ: a list view made and filled, made small
    # icons, and one shown (PROVISIONAL: not understood, as Q81CCE's
    # lv_delall). Masked: the notices' leftovers, as for Q81CCE; the
    # rectangle of a custom draw's prepaint and of a list view's items,
    # which COMCTL32 leaves as its stack had it; an item's state where its
    # mask holds none (TVIF_STATE).
    set(q51ccd_skip "\\|env2?\\|" "\\|mouse\\|" "\\|time\\|" ${cc470_tip_skip}
        "\\|nm\\|from=other\\|id=[0-9]+\\|code=-520$")
    if(NOT FOREVER95_WIN95_FONTS)
        list(APPEND q51ccd_skip "\\|ink\\|")
    endif()
    forever95_add_w95t_test(Q51CCD
        "3c06ce6dde8f87d605cf6e0dce8f2d8da84daba4f6e22a6f0313a54188c3799e"
        LOCAL_LIBRARIES "sys/COMCTL32.DLL"
                        "414ad041beda71f38aadf843b18e994d2a5c1f18d606be4a40c893f971896dca"
        LABELS comctl32
        UNINDEX
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
                "|lv_make|S|NCPAINT|lv|rgn=set" "|lv_make|S|NCPAINT|lv|w=1"
                "|lv_small|S|NCPAINT|lv|w=1" "|lv_small|S|NCPAINT|lv|rgn=set"
                "|ls_show|S|NCPAINT|ls|rgn=set" "|ls_show|S|NCPAINT|ls|w=1"
        MASK ${cc470_notice_masks}
             "(\\|cd2\\|rc=)-?[0-9]+,-?[0-9]+,-?[0-9]+,-?[0-9]+(\\|l=0x0000006[4-9AB])" "\\1*\\2"
             "(\\|cd2\\|rc=)-?[0-9]+,-?[0-9]+,-?[0-9]+,-?[0-9]+$" "\\1*"
             "(\\|tvd\\|mask=0x000000[0-9A-F][0-7]\\|)st=0x[0-9A-F]+" "\\1st=*"
        SKIP ${q51ccd_skip}
        TIMEOUT 120)

    # COMCTL32's image lists, toolbar and tooltips (Q49CCB), with Windows 95's
    # own COMCTL32 where a local copy is, held in order with the messages'
    # indexes left out. Replaced: the reference machine's console and the
    # thread ACTIVATEAPP names, as for Q48CCA, and its 24-bit screen, which an
    # ILC_COLORDDB list's bitmap and an icon's colour bitmap are made at; an
    # ILC_COLOR8 list's depth, 8 there and 4 here, as COMCTL32 asks
    # CreateHalftonePalette(NULL), which answers nothing here (PROVISIONAL:
    # what it answers there is unmeasured). Masked: the rectangle of the
    # toolbar's custom draw at prepaint, which COMCTL32 leaves as its stack had
    # it, and the toolbar's checksum, which differs between Windows 95's own
    # runs (run 6's is another). Left out, not understood yet: the mouse move
    # Windows 95 sends as one tip goes and the pointer stays on the next tool,
    # the parent's paint here after the toolbar's making (tbmake: erased, never
    # painted there), and the parent erased as the toolbar shrinks (resize). In
    # the committed tree the ink, Wine's fonts here.
    set(q49ccb_skip "\\|env2?\\|" "\\|mouse\\|"
        "\\|tt_st\\|0[5-7]\\|[SGR]\\|(SETCURSOR|MOUSEMOVE)\\|" "\\|tbmake\\|2[0-2]\\|[GDR]\\|PAINT\\|"
        "\\|resize\\|[0-9]+\\|[SGDR]\\|(ERASEBKGND|PAINT)\\|")
    if(NOT FOREVER95_WIN95_FONTS)
        list(APPEND q49ccb_skip "\\|ink\\|")
    endif()
    forever95_add_w95t_test(Q49CCB
        "f24cf2fbc2a20e79178824edc74da283e8c5c5ddfa48457c2c3df8dfb866a5e1"
        LOCAL_LIBRARIES "sys/COMCTL32.DLL"
                        "414ad041beda71f38aadf843b18e994d2a5c1f18d606be4a40c893f971896dca"
        LABELS comctl32
        UNINDEX
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
                "|ib=24|ix=null" "|ib=32|ix=null" "|cp=1|cb=24|" "|cp=1|cb=32|"
                "|f=0x00000009|ok=1|rc=0,0,16,16|img=64,64|ip=1|ib=8|ix=set"
                "|f=0x00000009|ok=1|rc=0,0,16,16|img=64,64|ip=1|ib=4|ix=set"
        MASK "(\\|cd2\\|rc=)-?[0-9]+,[0-9][0-9][0-9][0-9]+,-?[0-9]+,-?[0-9]+$" "\\1*"
             "(\\|crc\\|f=t1\\|sz=592,26\\|crc=)0x[0-9A-F]+" "\\1*"
        SKIP ${q49ccb_skip}
        TIMEOUT 120)

    # COMCTL32's tab control, header and property sheet (Q50CCC), with Windows
    # 95's own COMCTL32 where a local copy is, held in order with the
    # messages' indexes left out. Replaced: the reference machine's console
    # and the thread ACTIVATEAPP names, as for Q48CCA, and the bit 27 its keys
    # carried (rsv=4), as for Q31DLGX. Masked: the rectangles of custom draw
    # at prepaint, which COMCTL32 leaves as its stack had it, all zero here.
    # Left out, not understood yet: the sheet's tab control painted as a
    # page changes (stc there, other here) and the sheet's parent repainted
    # as it goes (ps_ok). In the committed tree the ink, Wine's fonts here.
    set(q50ccc_skip "\\|env2?\\|" "\\|mouse\\|"
        "\\|ps_(ctab|cstab|setc)\\|[0-9]+\\|G\\|PAINT\\|(stc|other)\\|"
        "\\|ps_ok\\|[0-9]+\\|[SGDR]\\|(NCPAINT|ERASEBKGND|PAINT)\\|" "\\|ps_ok\\|[0-9]+\\|[SR]\\|GETTEXT\\|")
    if(NOT FOREVER95_WIN95_FONTS)
        list(APPEND q50ccc_skip "\\|ink\\|")
    endif()
    forever95_add_w95t_test(Q50CCC
        "375ec67d02b961c3d212ebb2cc99586caaf993d1434c9f4c97a3b28b6c5825ee"
        LOCAL_LIBRARIES "sys/COMCTL32.DLL"
                        "414ad041beda71f38aadf843b18e994d2a5c1f18d606be4a40c893f971896dca"
        LABELS comctl32
        UNINDEX
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
                "|up=0|rsv=4" "|up=0" "|up=1|rsv=4" "|up=1"
        MASK "(\\|cd2\\|rc=)(0,0,0,0|[^|]*[0-9][0-9][0-9][0-9][0-9][^|]*)$" "\\1*"
        SKIP ${q50ccc_skip}
        TIMEOUT 120)

    # C03MD, the C runtime's start-up checked from its DLL, with Windows 95's
    # own MSVCRT20.DLL, which nobody may publish. The DLL imports
    # USER32's MessageBoxA, so the program runs only where USER32 exists.
    forever95_add_w95t_test(C03MD
        "bc4585467711a58036ccab8bed9c37501b8b7269ebaf67b023c5402c9ea53386"
        LOCAL_LIBRARIES "sys/MSVCRT20.DLL"
                        "4b3b86420b99341d00b2e55c6273f54e40595978c0c671c8d2f9430a075634ee"
        LABELS crt)

    # GALLERY, the common controls' gallery, with Windows 95's own COMCTL32 as
    # for Q48CCA: every page, held line for line to its end. Replaced: a
    # screenshot's file, which needs a file system; where MessageBoxA puts
    # GALLERY's About box (G08), two pixels left of Windows 95's (PROVISIONAL:
    # its centring rule, refitted when REGEDIT's two boxes are measured too).
    # Masked: the screenshots' checksums, and the notices' leftovers, as for
    # Q81CCE. Its eight shots are compared with run 3's pictures, which are
    # Windows 95's own (their CRCs are REF's), in the assets tree
    # (shots.gallery).
    forever95_add_w95t_test(GALLERY
        "0224a7b4dfb6a9edad0c253726a7e3200c7b0f72f3a5b40c145e25069d65c9e1"
        LOCAL_LIBRARIES "sys/COMCTL32.DLL"
                        "414ad041beda71f38aadf843b18e994d2a5c1f18d606be4a40c893f971896dca"
        LABELS comctl32
        REPLACE "|file=1|" "|file=0|"
                "|shotw|f=G08|c=#32770|r=164,198,484,324|" "|shotw|f=G08|c=#32770|r=162,198,482,324|"
        MASK ${cc470_notice_masks} "(\\|shotw?\\|f=G0[1-8]\\|.*crc=)0x[0-9A-F]+" "\\1*"
        SKIP "\\|env2?\\|"
        PIXELS
        SHOTS_RUNS run3
        TIMEOUT 60)

    # Q80SHL, SHELL32's unnamed functions and the calls TASKMAN and REGEDIT make
    # (run 8), with Windows 95's own COMCTL32, held line for line. Replaced, as
    # the reference machine's own: SHELL32 #2, #252 and #1217, which REGEDIT
    # does not call; the printer PrintDlgA found there, where this machine has
    # none, its SYSTEM.INI naming Program Manager, whose icon takes the first
    # minimized place, so every bar here is one place earlier, TSTRUN's console
    # and Program Manager among the top-level windows, TASKMAN's and REGEDIT's
    # keys from its history, its six-character computer name (ours is
    # FOREVER95), and what #181 answered for a NULL window. Masked: where each
    # export is in Windows 95's own DLLs, and the times.
    set(q80shl_replace
        "|o=2|r=0x0000CBEA|err=kept" "|o=2|r=null|err=127"
        "|o=252|r=0x0006802C|err=kept" "|o=252|r=null|err=127"
        "|o=1217|r=0x0000B407|err=kept" "|o=1217|r=null|err=127"
        "|boot|r=11|v=progman.exe" "|boot|r=1|v=-"
        "|rkey|k=tm|r=0" "|rkey|k=tm|r=2"
        "|rkey|k=rg|r=0" "|rkey|k=rg|r=2"
        "|fw|c=Progman|r=set|vis=1|ic=1|own=0|rc=0,456,160,480" "|fw|c=Progman|r=null"
        "|tops|n=2" "|tops|n=0"
        "|cn|after=cm|pos=320,456|" "|cn|after=cm|pos=160,456|"
        "|NCCALCSIZE|cn|w=1|rc=320,456,480,480" "|NCCALCSIZE|cn|w=1|rc=160,456,320,480"
        "|MOVE|cn|pos=320,456" "|MOVE|cn|pos=160,456"
        "|f=cn|show=2|min=320,456|rc=320,456,480,480" "|f=cn|show=2|min=160,456|rc=160,456,320,480"
        "|f=cm|show=2|min=160,456|rc=160,456,320,480" "|f=cm|show=2|min=0,456|rc=0,456,160,480"
        "|f=ch|show=2|min=480,456|rc=480,456,640,480" "|f=ch|show=2|min=320,456|rc=320,456,480,480"
        "|f=cd|show=2|min=0,432|rc=0,432,160,456" "|f=cd|show=2|min=480,456|rc=480,456,640,480"
        "|f=co|show=2|min=160,432|rc=160,432,320,456" "|f=co|show=2|min=0,432|rc=0,432,160,456"
        "|f=cx|show=2|min=320,432|rc=320,432,480,456" "|f=cx|show=2|min=160,432|rc=160,432,320,456"
        "|w=an|rc=160,456,320,480|" "|w=an|rc=0,456,160,480|"
        "|aroi|f=list|n=1|" "|aroi|f=list|n=0|"
        "|aroi|f=kids|n=1|" "|aroi|f=kids|n=0|"
        "|hkreg|f=null|t=1|r=31720|" "|hkreg|f=null|t=1|r=-4|"
        "|out=6|chg=7|" "|out=9|chg=10|"
        "|pdl|f=quiet|sz=66|fl=0x00000480|r=1|ext=0x00000000|dm=set|dn=set|dc=null"
        "|pdl|f=quiet|sz=66|fl=0x00000480|r=0|ext=0x00001008|dm=null|dn=null|dc=null")
    forever95_add_w95t_test(Q80SHL
        "1bcf68543a429f44c63a84c8d77e43b3f06e42f3db525327e39b7e811a2b1b6e"
        LOCAL_LIBRARIES "sys/COMCTL32.DLL"
                        "414ad041beda71f38aadf843b18e994d2a5c1f18d606be4a40c893f971896dca"
        LABELS comctl32
        REPLACE ${q80shl_replace}
        SKIP "\\|env2?\\|"
             "\\|top\\|"
             "\\|(rv|rvc|rvb|rend)\\|k=(tm|rg)\\|"
             "\\|pdn\\|"
        MASK "(\\|ordn?\\|d=[a-z]+\\|[on]=[^|]+\\|r=)0x[0-9A-F]+" "\\1*"
             "(\\|time\\|p=[a-z0-9]+\\|ms=)[0-9]+" "\\1*"
        TIMEOUT 60)

    # Q80RISK, the same program's risky cases: the Run box, the Shut Down box,
    # ArrangeIconicWindows on the desktop and PrintDlgA's default printer.
    # Replaced: our words in both boxes, at Windows 95's lengths; RunMRU, which
    # the reference machine had from an earlier run of TASKMAN's Run box
    # (SHOTST) and a fresh registry here lacks; the screenshots' files, which
    # need a file system; and the default printer the reference machine had,
    # where this one has none. Left out: the desktop's ArrangeIconicWindows,
    # which the probe skipped where Program Manager was minimized and runs here
    # (B5). Masked: the screenshots' checksums and the times.
    set(q80risk_replace
        "|rkey|k=before|r=0" "|rkey|k=before|r=2"
        "|t1=am, folder, or document,|t2= and Windows will open i"
        "|t1=am, a folder or a docume|t2=nt, and it will be opene"
        "|t=Shut Down Windows|" "|t=Shut Down|"
        "|t0=Are you sure you want to|t1=:" "|t0=Choose what happens next|t1=:"
        "|t0=&Shut down the computer?" "|t0=&Shut down this computer"
        "|t0=&Restart the computer?" "|t0=&Restart this computer"
        "|t0=Restart the computer in |t1=&MS-DOS mode?"
        "|t0=Restart this computer in|t1= &MS-DOS mode"
        "|t1=log on as a different us|t2=er?" "|t1=start a fresh session ag|t2=ain"
        "|file=1|" "|file=0|"
        "|ret|f=pd|r=0x00000001|err=kept|" "|ret|f=pd|r=0x00000000|err=kept|"
        "|pdr|ext=0x00000000|dm=set|dn=set" "|pdr|ext=0x00001008|dm=null|dn=null")
    forever95_add_w95t_test(Q80RISK
        "1bcf68543a429f44c63a84c8d77e43b3f06e42f3db525327e39b7e811a2b1b6e"
        LOCAL_LIBRARIES "sys/COMCTL32.DLL"
                        "414ad041beda71f38aadf843b18e994d2a5c1f18d606be4a40c893f971896dca"
        LABELS comctl32
        REPLACE ${q80risk_replace}
        SKIP "\\|env2?\\|"
             "\\|rend\\|k=before\\|"
             "\\|aic(w|skip)?\\|"
        MASK "(\\|shotw?\\|f=Q80[A-Z0-9]+\\|.*crc=)0x[0-9A-F]+" "\\1*"
             "(\\|time\\|p=[a-z0-9]+\\|ms=)[0-9]+" "\\1*"
             # ExitWindowsDialog's whole call in 500 ms steps: under TCG ours, which dims
             # the screen first, takes 750 ms or more, so this measures our speed.
             "(\\|xret\\|el=)[0-9]+" "\\1*"
        TIMEOUT 60)

    # Thread and process priorities (Q93PRIO, Q93WRAR.EXE /prio, ADR-207): the
    # values each call takes, refuses and reads back, a suspended thread's, an
    # ended one's while a handle names it, a child's through its handles, and
    # the answers for a handle that names nothing.
    forever95_add_w95t_test(Q93PRIO
        "893d79e13e07e82644cb84fe9b6f28e72dfdd5b18e474d0ea5927b5fb1ccad31"
        SKIP "\\|env2?\\|"
        LABELS "win32;thread")

    # CharToOemA (Q93OEM, Q93WRAR.EXE /oem): every byte's OEM byte, in place,
    # the empty string, and the pointers it refuses. Replaced: Windows 95 read
    # its source at 0x10, where its first megabyte is the MS-DOS arena any
    # program can read, and converted what lay there; here 0x10 is no readable
    # string: ERROR_INVALID_PARAMETER.
    forever95_add_w95t_test(Q93OEM
        "893d79e13e07e82644cb84fe9b6f28e72dfdd5b18e474d0ea5927b5fb1ccad31"
        SKIP "\\|env2?\\|"
        REPLACE "Q93OEM|call|c=badsrc|r=1|err=0x93939393" "Q93OEM|call|c=badsrc|r=0|err=0x00000057"
        LABELS win32)

    # EnumThreadWindows (Q93THRD, Q93WRAR.EXE /thread): a thread's top-level
    # windows in Z order, hidden, owned and tool ones among them and children
    # never, another thread's, a thread with none, thread 0, an id no thread has,
    # a callback that stops, and the order after two are raised; and
    # EnumChildWindows with no parent, FALSE.
    forever95_add_w95t_test(Q93THRD
        "893d79e13e07e82644cb84fe9b6f28e72dfdd5b18e474d0ea5927b5fb1ccad31"
        SKIP "\\|env2?\\|"
        LABELS win32)

    # DlgDirListA, LB_DIR and CB_DIR (Q93WRAR, Q93WRAR.EXE alone) over a folder
    # the probe makes on C: (files with each attribute, a long name and a mixed
    # case one, two folders): WinRAR's own call for its drives, every DDL_ mask,
    # a sorted and an unsorted list, a spec with a folder, a bare folder, one
    # not there, a missing list, posted messages, and the two messages direct.
    # A D: as the reference machine had one, there its empty CD-ROM drive.
    forever95_add_w95t_test(Q93WRAR
        "893d79e13e07e82644cb84fe9b6f28e72dfdd5b18e474d0ea5927b5fb1ccad31"
        DISK w95t
        SLAVE_DRIVE flop
        SKIP "\\|env2?\\|"
        TIMEOUT 60
        LABELS win32)

    # FindExecutableA (Q93FEXE, Q93WRAR.EXE /findexe) over a folder the probe
    # makes on C:: a document with an association, by its full path, in lower
    # case and by its long name, a program and a batch file, no association, no
    # extension, a file or folder not there, and the current folder. Replaced:
    # Windows 95's txtfile command names C:\WINDOWS\NOTEPAD.EXE, ours
    # notepad.exe; and an empty name, which Windows 95 answered with its
    # COMMAND.COM (PROVISIONAL here: no extension, 31).
    forever95_add_w95t_test(Q93FEXE
        "893d79e13e07e82644cb84fe9b6f28e72dfdd5b18e474d0ea5927b5fb1ccad31"
        DISK w95t
        SKIP "\\|env2?\\|"
        REPLACE "|res=C:\\WINDOWS\\NOTEPAD.EXE|" "|res=notepad.exe|"
                "Q93FEXE|fexe|c=empty|r=42|err=0x00000002|r0=0x00000043"
                "Q93FEXE|fexe|c=empty|r=31|err=0x00000002|r0=0x00000000"
                "Q93FEXE|fexer|c=empty|res=C:\\WINDOWS\\COMMAND.com|cd=C:\\W95T"
                "Q93FEXE|fexer|c=empty|res=|cd=C:\\W95T"
        MASK "(\\|fexe\\|c=(txt|txtpath|lower|long|cwd)\\|r=42\\|err=0x00000000\\|r0=)0x[0-9A-F]+$"
             "\\1first"
        TIMEOUT 60
        LABELS win32)

    # The DDEML client (Q93DDE, Q93WRAR.EXE /dde, ADR-208) against raw DDE servers
    # on two threads of the probe's own, among windows that only watch. Left out:
    # the order DdeConnect asks the windows in, Z order, where this kernel has s2,
    # made last on another thread, above o3 and o4, which Windows 95 raised only
    # when their own thread looked at its queue; with it, which windows the third
    # walk asked before s2 answered. Masked: the values of handles and atoms.
    forever95_add_w95t_test(Q93DDE
        "893d79e13e07e82644cb84fe9b6f28e72dfdd5b18e474d0ea5927b5fb1ccad31"
        SKIP "\\|env2?\\|"
             "\\|ev\\|c=(none|s1)\\|i=[0-9]+\\|who=[a-z0-9]+\\|m=0x000003E0\\|"
             "\\|(evn|ev|evx)\\|c=both\\|"
        MASK "(\\|init2?\\|r=0x00000000\\|id=)0x[0-9A-F]+" "\\1*"
             "(\\|hsz\\|none=)0x[0-9A-F]+(\\|again=)0x[0-9A-F]+(\\|srv=)0x[0-9A-F]+" "\\1*\\2*\\3*"
             "(\\|other\\|h=)0x[0-9A-F]+" "\\1*"
             "(\\|evx\\|c=[a-z]+\\|i=[0-9]+\\|lo=)0x[0-9A-F]+(\\|hi=0x00000020\\|x=0x00000000)"
             "\\1*\\2"
             "(\\|evx\\|c=[a-z]+\\|i=[0-9]+\\|lo=0x0000[0-9A-F]+\\|hi=)0x[0-9A-F][0-9A-F][0-9A-F][0-9A-F]([0-9A-F][0-9A-F][0-9A-F][0-9A-F]\\|x=0x00000001)"
             "\\1*\\2"
             "(\\|cb\\|c=ended\\|t=0x000080C2\\|f=0x00000000\\|cv=)0x[0-9A-F]+" "\\1*"
        TIMEOUT 60
        LABELS win32)

    # The DDEML client's transactions (Q97DDE2, Q97SEND2.EXE /dde2), against a
    # raw DDE server on another thread: PackDDElParam with real blocks;
    # REQUEST, POKE, ADVSTART and ADVSTOP, synchronous and TIMEOUT_ASYNC, with
    # XTYP_XACT_COMPLETE and XTYP_ADVDATA; DdeInitializeA again. Replaced: the
    # request's data size, which is GlobalSize's rounding of the server's
    # 12-byte block, 32 on Windows 95 and 12 here. Masked: a packed lParam's
    # value, a token and an atom; the block UnpackDDElParam gives back, another
    # value naming the block on Windows 95 and the block itself here; what an
    # advise's block holds past its four bytes, which Windows 95 left as its
    # memory had it.
    # WM_SETTINGCHANGE (Q95SPI, Q95TRAY2.EXE /spi): SystemParametersInfoA setting
    # the work area and the double-click time with each mix of
    # SPIF_UPDATEINIFILE and SPIF_SENDCHANGE, and the windows that hear it:
    # shown, hidden, owned, disabled, minimized and maximized ones, another
    # thread's, a busy thread's and another process's, never a child.
    # Replaced: timeGetTime as Q98WAIT2's. Masked: when each window heard it
    # and how long each call took; where the minimized window lay, one place
    # on from Program Manager's icon on the reference machine; the empty
    # DoubleClickSpeed its WIN.INI held.
    forever95_add_w95t_test(Q95SPI
        "9b023f447c8ddcbd2a3ce148fb2b3c4f33e7dcbaf8c60671ec874907f6f6a6c0"
        DISK w95t_copyb
        SKIP "\\|env2?\\|"
        REPLACE "Q95SPI|bind|clk=mm|" "Q95SPI|bind|clk=tick|"
        MASK "(\\|rx\\|c=[a-z0-9]+\\|w=[a-z]\\|n=1\\|t=)[0-9-]+" "\\1*"
             "(\\|spi\\|c=[a-z0-9]+\\|.*\\|el=)[0-9]+" "\\1*"
             "(\\|case\\|c=[a-z0-9]+\\|ds=)[0-9]+" "\\1*"
             "(\\|mr=)[0-9]+,456,[0-9]+,480" "\\1slot"
             "(\\|w=m\\|live=1\\|v=1\\|i=1\\|x=0\\|en=1\\|rc=)[0-9]+,456,[0-9]+,480" "\\1slot"
             "(\\|speed\\|at=[a-z]+\\|reg=0\\|t=0\\|rv=-\\|)ini=.*" "\\1ini"
        TIMEOUT 60
        LABELS win32)

    forever95_add_w95t_test(Q97DDE2
        "60feb06bedf0fd73854e544d5acee0e01cad79b2fa2ccc9093608dfe71d510b7"
        SKIP "\\|env2?\\|"
        REPLACE "Q97DDE2|xdata|c=req|n=15|" "Q97DDE2|xdata|c=req|n=8|"
        MASK "(\\|pack\\|c=[a-z]+\\|p=other\\|ur=1\\|lo=)other" "\\1same"
             "(\\|pack\\|c=ackh\\|p=other\\|ur=1\\|lo=same\\|hi=)other" "\\1same"
             "(\\|packx\\|c=[a-z]+\\|pv=)0x[0-9A-F]+" "\\1*"
             "(\\|evb\\|c=advstart(_a)?\\|i=0\\|sz=32\\|hd=0x00002000\\|cf=1\\|t=).*" "\\1*"
        TIMEOUT 60
        LABELS win32)

    # GMEM_DDESHARE blocks (Q93SHR, Q93WRAR.EXE /share): ordinary blocks of the
    # process's own heap, which a child cannot reach (ADR-208). Masked: the
    # blocks' addresses. Replaced: the parent's address read in the child, which
    # on Windows 95 held the child's own heap, the same program's, and here
    # nothing the child may read.
    forever95_add_w95t_test(Q93SHR
        "893d79e13e07e82644cb84fe9b6f28e72dfdd5b18e474d0ea5927b5fb1ccad31"
        SKIP "\\|env2?\\|"
        REPLACE "|dread=1|dtext=........" "|dread=0|dtext="
        MASK "(\\|blk\\|c=[a-z]+\\|h=)0x[0-9A-F]+(\\|p=)0x[0-9A-F]+" "\\1*\\2*"
        TIMEOUT 60
        LABELS win32)

    # SHELL32's calls for files (Q85SHL2, ADR-217's probe), on a disk with a
    # Windows folder: SHAddToRecentDocs's shortcuts and RecentDocs' values, from
    # a child, and its clear; SHGetFileInfoA for a drive, a folder, a program, a
    # document, a picture, a DLL, a batch file, an unknown type, missing files
    # named by their attributes, and its edges; SHFileOperationA's deletes into
    # the Recycle Bin, its folder, desktop.ini and INFO's records. Held to the
    # special folders' phase. The disk and the registry start as the reference
    # machine's did: one shortcut in Recent and its value, and a bitmap's open
    # command. Left out: the calls the probe found; the empty CD-ROM drive E:
    # and the Start menu's Notepad.lnk the reference machine had; the shortcuts'
    # bytes, which hold the files' times; SHGFI_SYSICONINDEX's image lists and
    # its lines, which COMCTL32 makes on Windows 95 and this kernel's SHELL32
    # does not; where INFO lies in RECYCLED's listing, which Windows 95 wrote
    # after the probe's three calls had moved their files, and this kernel as
    # each call ends. Replaced: the size of this disk's stand-in for Notepad,
    # which the shortcut to it records; the attributes Windows 95 wrote in the
    # shortcut to a missing document, values without a meaning; the types
    # SHGFI_EXETYPE reads in the stand-ins for Notepad, Windows Help and the
    # console program, which are text, and in its COMMAND.COM, which it lacks;
    # the last error the first icon or name of a few targets left at 0. Masked:
    # the pictures' depth and CRCs, the screen's depth and ours in the committed
    # build; the system image list's index of a file's icon, which Windows 95
    # gives in the order it met them; when the files went into the bin, and how
    # long before the probe read INFO, a second at most.
    forever95_add_w95t_test(Q85SHL2
        "53df9b4f342c4f3fec07b879248c248e2a82e4e4700cd2ba6c0fd56d13e93307"
        DISK w95t_recent
        REGISTRY "${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t_recent_paint.txt"
        SKIP "\\|env2?\\|" "\\|time\\|p=" "\\|ord\\|" "\\|bind\\|" "\\|setup\\|"
             "\\|(lkb|boxes)\\|"
             "\\|bls\\|n=INFO\\|"
             "\\|il\\|" "\\|fi\\|f=[a-z]+\\|c=x[lso]\\|"
             "\\|(fi|fic|fin|fty)\\|f=(cd|lnk)\\|"
        REPLACE "Q85SHL2|lnk2|fs=34304|" "Q85SHL2|lnk2|fs=103|"
                "|n=Nosuch.lnk|sz=330|hs=0x0000004C|cl=0x88BA47D7|fl=0x0000001B|fa=0xBFF74AAC"
                "|n=Nosuch.lnk|sz=330|hs=0x0000004C|cl=0x88BA47D7|fl=0x0000001B|fa=0x00000000"
                "Q85SHL2|fi|f=exe|c=exe|r=0x04004550|e=0|" "Q85SHL2|fi|f=exe|c=exe|r=0|e=k|"
                "Q85SHL2|fi|f=hlp|c=exe|r=0x030A454E|e=0|" "Q85SHL2|fi|f=hlp|c=exe|r=0|e=k|"
                "Q85SHL2|fi|f=con|c=exe|r=0x00004550|e=0|" "Q85SHL2|fi|f=con|c=exe|r=0|e=k|"
                "Q85SHL2|fi|f=self|c=exe|r=0x04004550|e=0|" "Q85SHL2|fi|f=self|c=exe|r=0x04004550|e=k|"
                "Q85SHL2|fi|f=com|c=exe|r=0x00005A4D|" "Q85SHL2|fi|f=com|c=exe|r=0|"
                "Q85SHL2|fi|f=c|c=il|r=1|e=0|" "Q85SHL2|fi|f=c|c=il|r=1|e=k|"
                "Q85SHL2|fi|f=bmp|c=inf|r=1|e=0|" "Q85SHL2|fi|f=bmp|c=inf|r=1|e=k|"
        MASK "(\\|brf\\|i=[0-9]+\\|hd=20\\|ix=[0-9]+\\|dr=2\\|sz=[0-9]+\\|)du=[01]\\|dl=[01]" "\\1now"
             "(\\|fic\\|.*\\|bp=)[0-9]+(\\|cn=)0x[0-9A-F]+(\\|cm=)0x[0-9A-F]+" "\\1*\\2*\\3*"
             "(\\|brt\\|i=[0-9]+\\|)tl=0x[0-9A-F]+\\|th=0x[0-9A-F]+" "\\1time"
             "(\\|fi\\|f=(exe|txt|bmp|dll|bat|unk|rel|missx|missu|miss|com|self|con|hlp)\\|c=[a-z]+\\|r=1\\|e=[0-9k]+\\|ic=s\\|sii=)[0-9]+" "\\1n"
        UNTIL_LINE "|phase|p=csidl"
        TIMEOUT 60
        LABELS win32)

    # SHELL32's folder box and ADVAPI32's RegConnectRegistryA, each case in a
    # child of its own (Q85RISK, Q85SHL2.EXE /risky): SHBrowseForFolderA in
    # REGEDIT's form and in the folder form, the box, its controls, its tree
    # item by item and the callback's order, each cancelled; then
    # RegConnectRegistryA for this machine, its roots, a key that is none, no
    # place for the result, and any machine named, this one too. Left out: the
    # reference machine's items this machine does not show, its D: and E:
    # drives, Control Panel, Printers, Dial-Up Networking, Network Neighborhood
    # with Entire Network under it, My Briefcase and Online Services. Replaced:
    # COMCTL32, which SHELL32 had loaded there; REGEDIT's form as Windows 95
    # shows it with no network (NoNetHood, R47: one item with no label and
    # nothing under it); the folder form's count, and the Recycle Bin's place
    # and its picture, full there; the pictures the probe could write there;
    # the length of the reference machine's name, which REGEDIT asks for (ours
    # is FOREVER95). Masked: the pictures' checksums, held in the assets tree;
    # the last error the box leaves, the probe's own failed picture's here; how
    # long each box was up and each child took. Its pictures, run 9's BF01 and
    # BF02, differ in the namespace above.
    forever95_add_w95t_test(Q85RISK
        "53df9b4f342c4f3fec07b879248c248e2a82e4e4700cd2ba6c0fd56d13e93307"
        DISK w95t
        PIXELS
        SHOTS_RUNS run9
        SKIP "\\|env2?\\|" "\\|time\\|p="
             "\\|tvi\\|f=bfn\\|i=1\\|" "\\|tvt\\|f=bfn\\|n=14\\|t0=Entire Network$"
             "\\|tvi\\|f=bfd\\|i=3\\|d=2\\|" "\\|tvi\\|f=bfd\\|i=([4-8]|1[01])\\|"
             "\\|tvt\\|f=bfd\\|n=[0-9]+\\|t0=(W95tflop \\(D:\\)| \\(E:\\)|Control Panel|Printers|Dial-Up Networking|Network Neighborhood|My Briefcase|Online Services)$"
        REPLACE "Q85RISK|bind|shell=s|comctl=s|" "Q85RISK|bind|shell=s|comctl=0|"
                "|tv|f=bfn|n=2|" "|tv|f=bfn|n=1|"
                "|tvi|f=bfn|i=0|d=0|st=0x00000062|" "|tvi|f=bfn|i=0|d=0|st=0x00000042|"
                "|tvt|f=bfn|n=20|t0=Network Neighborhood" "|tvt|f=bfn|n=0|t0=-"
                "|tv|f=bfd|n=12|" "|tv|f=bfd|n=4|"
                "|tvi|f=bfd|i=9|d=1|st=0x00000000|ch=0|cur=0|sii=32|ssi=32"
                "|tvi|f=bfd|i=3|d=1|st=0x00000000|ch=0|cur=0|sii=31|ssi=31"
                "|file=1|" "|file=0|"
                "Q85RISK|rcm|r=1|n=6" "Q85RISK|rcm|r=1|n=9"
        MASK "(\\|shotw?\\|f=BF0[12]\\|.*crc=)0x[0-9A-F]+" "\\1*"
             "(\\|bfr\\|f=bf[nd]\\|r=0\\|e=)[0-9k]+(\\|el=)[0-9]+" "\\1*\\2*"
             "(\\|kid\\|.*\\|el=)[0-9]+" "\\1*"
        TIMEOUT 90
        LABELS win32)

    # SHAddToRecentDocs (Q98SHL4, Q98SHL3.EXE /recent): a Readme.txt from two
    # folders, documents of five classes the probe makes (an open verb, a
    # print verb only, no verb, no class, a class never made), twenty-five
    # documents past the list's fifteen, then the clear; the shortcuts that
    # came and went, RecentDocs' values and MRUList after each. The disk and
    # RecentDocs start as the reference machine's did. Left out: the calls the
    # probe looks for, SHGetDesktopFolder among them, which only its bin's
    # phases use.
    forever95_add_w95t_test(Q98SHL4
        "21159ce2b471dda8f1ff248270e2d9759df517328aad072d1d95a59f4fa63184"
        DISK w95t_recent
        REGISTRY "${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t_recent_docs.txt"
        SKIP "\\|env2?\\|" "\\|time\\|p=" "\\|ord\\|" "\\|bind\\|"
        TIMEOUT 60
        LABELS win32)

    # Under our shell as copy B's probes ran under Explorer (Q98SHLE,
    # Q98EXPL.EXE /explorer, ADR-222): SHAddToRecentDocs with RecentDocs at its
    # fifteen, the least recent letter taken each time; and MessageBoxA's boxes
    # of one to four lines, owned and not, on the work area the taskbar leaves.
    # Left out: the calls the probe looks for, SetTimeZoneInformation among
    # them, which only its Q98TZ mode uses. Masked: RecentDocs' CRC, whose
    # stand-in documents are not the reference's. Up to COMDLG32's prompts,
    # which group 5 builds.
    forever95_add_w95t_test(Q98SHLE
        "ba553caaa36fa7202eb96c205cb1bdcfcf2d9f86757a999d298d27e82b8b03e2"
        SHELL
        DISK w95t_shell
        REGISTRY "${CMAKE_CURRENT_SOURCE_DIR}/disks/w95t_shle_docs.txt"
        SKIP "\\|env2?\\|" "\\|time\\|p=" "\\|ord\\|" "\\|bind\\|"
        MASK "(\\|ks\\|k=rd\\|r=0\\|n=16\\|ok=1\\|)crc=0x[0-9A-F]+" "\\1crc"
        UNTIL_LINE "|phase|p=prompts"
        TIMEOUT 60
        LABELS gui)

    # Q98EXPL's changes on the disk under the shell (Q98NOT1-4; ADR-222, ADR-227):
    # a folder window in Details over a folder of the probe's own, each change
    # read back from the window, plain and with SHChangeNotify, the window
    # behind and minimized, and its folder renamed and removed. The times
    # each change took to show, and the window's to open, are masked: run 11
    # measured 1.9-2.1 s. So is the count a removal leaves: the probe reads
    # the count and then the items with separate sends, and here the window's
    # merge can fall between them, where Windows 95 gave the sender back the
    # CPU after each answer (PROVISIONAL; queued).
    foreach(mode IN ITEMS 1 2 3 4)
        forever95_add_w95t_test(Q98NOT${mode}
            "ba553caaa36fa7202eb96c205cb1bdcfcf2d9f86757a999d298d27e82b8b03e2"
            SHELL
            DISK w95t_shell
            SKIP "\\|env2?\\|" "\\|time\\|p=" "\\|ord\\|" "\\|bind\\|"
            MASK "\\|t=[0-9]+\\|pl=[0-9]+" "|t|pl"
                 "(\\|fo\\|ok=1\\|w=1\\|lv=1\\|n=[0-9]+\\|el=)[0-9]+$" "\\1any"
                 "(\\|chg\\|c=(delete|hide)\\|how=[a-z]+\\|seen=1\\|t\\|pl\\|n0=[0-9]+\\|n1=)[0-9]+$"
                 "\\1any"
            TIMEOUT 120
            LABELS gui)
        # Under the other tests' load a change can take past the probe's 3 s.
        set_tests_properties(w95t.q98not${mode} PROPERTIES RUN_SERIAL TRUE)
    endforeach()

    # SHOTS' run 11 folder modes under the shell (ADR-231). Each mode runs alone,
    # on copy B's disk with what Windows 95's session had carried into it made
    # again: the CW_USEDEFAULT places its earlier windows had used (CASCADE), its
    # clock (RTC) and Explorer's registry values (the preset); and each is held
    # to that mode's trace. Left out everywhere: the environment lines, which
    # name the reference's display, and the pointer's moves. Masked everywhere:
    # - the windows' and the screen's CRCs (shots.folders compares the pixels,
    #   ADR-234), and whether SHOTS could write its BMPs;
    # - ShellExecuteA's answer for a folder, 7207 there and 33 here (ADR-228),
    #   and how long it took;
    # - the type-ahead's laps, counted in Windows 95's 55 ms ticks there;
    # - an owner-drawn address box's item data, read as text, a pointer in the
    #   shell's own memory, and a label's edit's text, which another process
    #   reads as the edit's own here (ADR-097);
    # - the session's selection on the desktop: My Computer's icon until
    #   SHOTSW12, the Recycle Bin's after it;
    # - the rows and buttons with nothing behind them, grayed here ("Keep them
    #   grayed"), and New's and Send To's popups, which Windows 95 fills only as
    #   they open, so that GetMenuState counts its placeholders.
    # Replaced or masked everywhere: the Undo Rename the session had left, and
    # the text an icon's control in a message box or a template's box has there.
    set(shots_id "4d71d62fbaca6f6698e6421ff71908b8f67fcea69912e8a4d1cc40daed877ee2")
    set(shots_skip "\\|env2?\\|" "\\|mouse\\|")
    set(shots_masks
        "(crc=)0x[0-9A-F]+" "\\1*"
        "(\\|file=)[01]" "\\1*"
        "(\\|exec\\|f=[^|]*\\|r=)(7207|33)\\|ms=[0-9]+" "\\1ok|ms=*"
        "(\\|lap\\|f=[a-z0-9]+\\|k=[A-Z0-9]\\|ms=)[0-9]+" "\\1*"
        "(\\|comboi\\|f=[a-z0-9]+\\|i=[0-9]+\\|len=4\\|d=set\\|tx=).*$" "\\1*"
        "(\\|shotcs\\|f=[A-Z0-9]+\\|i=[0-9]+\\|st=0x540000C5\\|ex=0x00000000\\|tx=).*$" "\\1*"
        "(\\|st=0x50020003\\|ex=0x00000004\\|tx=).*$" "\\1*"
        "(\\|shotli\\|f=[A-Z0-9]+\\|l=[0-9]+\\|i=[01]\\|b=(4,0,70,53|7,75,68,128)\\|ic=13,(0,61,36|75,61,111)\\|s=0x0000000)[0-3]$"
        "\\1*"
        "(\\|shotl\\|f=[A-Z0-9]+\\|l=[0-9]+\\|n=2\\|v=0\\|fo=)[01]$" "\\1*"
        "(\\|shotbi\\|f=[a-z0-9]+\\|i=[0-9]+\\|ok=1\\|cmd=(28726|28727|28696|28697|28698|28699|28691)\\|bm=[0-9]+\\|st=)0x0000000[04]"
        "\\1*"
        "(\\|(menui|shotmi)\\|f=[A-Za-z0-9]+\\|m=[0-9]+\\|i=[0-9]+\\|(id=-?[0-9]+|r=[0-9,]+\\|how=[0-9]+)\\|st=)0x[0-9A-F]+(\\|tx=(&Print|&Quick View|Cu&t|&Copy|Create &Shortcut|P&roperties|&Explore|For&mat\\.\\.\\.|&Options\\.\\.\\.|Cu&t_Ctrl\\+X|&Copy_Ctrl\\+C|&Paste_Ctrl\\+V|Paste &Shortcut|Se&nd To|Ne&w)$)"
        "\\1*\\4")
    set(shots_replace
        "|st=0x00000080|tx=&Undo Rename" "|st=0x00000081|tx=&Undo"
        "|st=0x50000003|ex=0x00000004|tx=??" "|st=0x50000003|ex=0x00000004|tx=")

    function(shots_hold mode places minute disk)
        cmake_parse_arguments(HOLD "" "UNTIL_LINE" "SKIP;REPLACE;MASK;LOCAL_WINDOWS;REGISTRY"
                              ${ARGN})
        set(preset "${CMAKE_SOURCE_DIR}/tests/disks/w95t_shots_reg.txt")
        if(HOLD_REGISTRY)
            set(preset)
            foreach(file IN LISTS HOLD_REGISTRY)
                list(APPEND preset "${CMAKE_SOURCE_DIR}/tests/disks/${file}")
            endforeach()
        endif()
        set(until)
        if(HOLD_UNTIL_LINE)
            set(until UNTIL_LINE "${HOLD_UNTIL_LINE}")
        endif()
        set(windows)
        if(HOLD_LOCAL_WINDOWS)
            set(windows LOCAL_WINDOWS ${HOLD_LOCAL_WINDOWS})
        endif()
        forever95_add_w95t_test(SHOTS${mode} "${shots_id}"
            SHELL
            PIXELS
            DISK w95t_${disk}
            ${windows}
            REGISTRY ${preset}
            CASCADE ${places}
            RTC "2026-11-19T${minute}:00"
            ${until}
            SKIP ${shots_skip} ${HOLD_SKIP}
            REPLACE ${shots_replace} ${HOLD_REPLACE}
            MASK ${shots_masks} ${HOLD_MASK}
            TIMEOUT 150
            LABELS gui)
    endfunction()

    # The first window, its views, and Notepad's tail left for CS_BYTEALIGNCLIENT
    # (V4: NOTEPAD.EXE is a local file); the views and their streams (W4, W13).
    shots_hold(V4 2 10:02 shots UNTIL_LINE "NOTEPAD.EXE")
    shots_hold(W4 1 10:03 shots)
    shots_hold(W13 2 10:04 shots)
    # The toolbar's views and the address box, up to its pick, which Windows 95's
    # click left without a second window (PROVISIONAL, run 12): F02 back where its
    # view round trip leaves it there (PROVISIONAL).
    shots_hold(W5 3 10:04 shots
        UNTIL_LINE "|wins|f=picked|"
        REPLACE "|i=1|b=196,0,244,53|ic=196,0,244,36|s=0x00000000"
                "|i=1|b=88,0,136,53|ic=88,0,136,36|s=0x00000000"
                "|i=1|lb=209,38,231,53|len=3|tx=F02" "|i=1|lb=101,38,123,53|len=3|tx=F02")
    shots_hold(W14 4 10:04 shots)
    # Sizes and the drive's free space, which our test volume decides.
    shots_hold(W6 0 10:05 shots
        MASK "(\\|freeex\\|found=1\\|ok=1\\|akb=)[0-9]+(\\|tkb=[0-9]+\\|fkb=)[0-9]+" "\\1*\\2*"
             "(Free Space: )[0-9.]+GB" "\\1*GB"
             "(\\|sub\\|f=computer\\|i=0\\|s=3\\|len=6\\|tx=)[0-9.]+GB" "\\1*GB")
    # Renaming: refused names, a name that grows, an emptied one.
    shots_hold(W7 2 10:06 shots)
    shots_hold(W15 3 10:06 shots)
    # New's rows: Windows 95 draws Text Document's owner-drawn with its icon, 17
    # further across where SHOTS clicks it, and its rename edits came with ids 0
    # (both PROVISIONAL).
    shots_hold(W16 4 10:07 shots
        REPLACE "|at|want=285,183|got=285,183" "|at|want=268,183|got=268,183"
                "|at|want=285,226|got=285,226" "|at|want=268,226|got=268,226"
                "|at|want=285,209|got=285,209" "|at|want=268,209|got=268,209"
                "|c=Edit|id=0|r=178,169,237,199|" "|c=Edit|id=2|r=178,169,237,199|"
                "|c=Edit|id=0|r=168,244,247,261|" "|c=Edit|id=4|r=168,244,247,261|")
    # Type-ahead, arranging, Auto Arrange, the rubber band.
    shots_hold(W8 0 10:08 shots)
    shots_hold(W9 1 10:08 shots)
    shots_hold(W17 2 10:08 shots)
    shots_hold(W10 3 10:09 shots)
    # The selection's menus and the bar's.
    shots_hold(W11 4 10:09 shots)
    shots_hold(W18 0 10:10 shots)
    # Our words where SHELL32's are, in the about box and the confirmation
    # boxes, but in a build that carries Windows 95's (FOREVER95_WIN95_ABOUT).
    set(shots_about_words)
    set(shots_replace_words)
    set(shots_special_words)
    if(NOT FOREVER95_WIN95_ABOUT)
        set(shots_about_words
            "|i=6|st=0x5000008C|ex=0x00000004|tx=Microsoft Windows"
            "|i=6|st=0x5000008C|ex=0x00000004|tx=Windows"
            "|i=7|st=0x5000008C|ex=0x00000004|tx=Windows 95 "
            "|i=7|st=0x5000008C|ex=0x00000004|tx=Forever95"
            "|i=8|st=0x50000080|ex=0x00000004|tx=Copyright ? 1981-1996 Mi"
            "|i=8|st=0x50000080|ex=0x00000004|tx=Copyright ? 2026 Davide "
            "|i=11|st=0x50000080|ex=0x00000004|tx=User95"
            "|i=11|st=0x50000080|ex=0x00000004|tx=Apache-2.0 OR LGPL-2.1-o")
        set(shots_replace_words
            "|tx=This folder already cont" "|tx=This folder already hold"
            "|tx=Would you like to replac" "|tx=Replace the file that is"
            "|tx=5 bytes_modified on Frid" "|tx=5 bytes_last changed Fri"
            "|tx=20 bytes_modified on Fri" "|tx=20 bytes_last changed Fr")
        set(shots_special_words
            "|i=10|st=0x40020080|ex=0x00000004|tx=Are you sure you want to"
            "|i=10|st=0x40020080|ex=0x00000004|tx=Move '%1' to the Recycle"
            "|i=14|st=0x40020080|ex=0x00000004|tx=Are you sure you want to"
            "|i=14|st=0x40020080|ex=0x00000004|tx=Delete '%1'?"
            "|tx=The file '%1' is a read-" "|tx='%1' is a read-only file"
            "|tx=The file '%1' is a syste" "|tx='%1' is a system file. W"
            "|tx=The file 'Tool' is a pro" "|tx='Tool' is a program. Wit"
            "|tx=The file 'ReadOnly' is a" "|tx='ReadOnly' is a read-onl"
            "|tx=The file '%1' is a progr" "|tx='%1' is a program. Witho")
    endif()
    # The bin's menus and the about box: its words are ours (Forever95, the
    # copyright and the licence), its memory and resources this machine's, and
    # its etched line has no WS_EX_STATICEDGE here (PROVISIONAL).
    shots_hold(W12 2 10:11 shots
        REPLACE "|i=5|st=0x40000003|ex=0x00000004|tx=?" "|i=5|st=0x40000003|ex=0x00000004|tx="
                ${shots_about_words}
                "|i=13|st=0x50000010|ex=0x00020004|tx=" "|i=13|st=0x50000010|ex=0x00000004|tx="
        MASK "(\\|shotcs\\|f=W62\\|i=1[57]\\|st=0x50000080\\|ex=0x00000004\\|tx=).*$" "\\1*")
    # Seventeen windows (V5): the processes are ours, SHELL.EXE in Explorer's
    # place with a thread fewer before and after, one a window as Explorer's.
    shots_hold(V5 3 10:11 shots
        REPLACE "procs|f=before|ok=1|n=7|expl=1|th=3" "procs|f=before|ok=1|n=3|expl=0|th=2"
                "procs|f=all|ok=1|n=7|expl=1|th=20" "procs|f=all|ok=1|n=3|expl=0|th=19"
                "procs|f=after|ok=1|n=7|expl=1|th=3" "procs|f=after|ok=1|n=3|expl=0|th=2")
    shots_hold(W19 0 10:11 shots)
    shots_hold(W20 2 10:12 shots)
    # Notepad's Open box in Details (E7; NOTEPAD.EXE a local file): the header,
    # the columns' texts, the header's sort by size, and Details not kept for
    # the next box. Up to the box a new Notepad opens in C:\WINDOWS, whose
    # folder holds the reference's own files.
    set(shots_notepad "NOTEPAD.EXE" "6bcd5e9cbe1605fa2f36ad0f5a6d65bff016c52806afa44adde7d0932839b324")
    shots_hold(E7 0 10:12 shots LOCAL_WINDOWS ${shots_notepad} UNTIL_LINE "|items|f=next|")
    # Streams (V6): StreamMRU's slots are ours, and the padding of Explorer's
    # records its memory's (PROVISIONAL).
    shots_hold(V6 0 10:13 shots
        SKIP "\\|kvb\\|f=streams\\|at=60\\|"
        MASK "(\\|kv\\|f=streams\\|k=)[0-9]+" "\\1*"
             "(\\|kvb\\|f=streams\\|at=0\\|b=1C00)[0-9A-F][0-9A-F][0-9A-F][0-9A-F]" "\\1****")
    # The bin: a restore onto a taken name, the replace box's words ours (B4);
    # special files' boxes, their words ours, and INFO, whose records are listed
    # and stamped as this run made them (B5); Shift+Del from the bin,
    # desktop.ini as ours writes it (W22; Windows 95 rewrites it, 69 bytes and
    # hidden only). B17's list is read after the window trees, a second after
    # Yes to All sent Tool to the bin, and the view's merge of that change comes
    # 2 s after it (98N1): on a loaded host the reading takes longer than the
    # second, and Tool has gone from the list. Its count, its focus and Tool's
    # lines are left out; the other three items are held.
    shots_hold(B4 0 10:20 shots
        REGISTRY w95t_shots_b4_reg.txt
        REPLACE ${shots_replace_words})
    shots_hold(B5 1 10:21 shots_b5
        SKIP "\\|binf\\|n=INFO\\|"
             "\\|shotl[it]\\|f=B17\\|l=0\\|i=3\\|"
        REPLACE ${shots_special_words}
        MASK "(\\|bytesb\\|f=info\\|at=[0-9]+\\|b=)[0-9A-F]+" "\\1*"
             "(\\|shotl\\|f=B17\\|l=0\\|n=)[34](\\|v=0\\|fo=)(3|-1)$" "\\1*\\2*")
    shots_hold(W22 3 10:22 shots_w22
        SKIP "\\|binf\\|n=INFO\\|"
        REPLACE "|binf|n=desktop.ini|a=0x00000002|sz=69" "|binf|n=desktop.ini|a=0x00000022|sz=65")

    # SHOTS's modes that photograph the Registry Editor, which ran under
    # Program Manager, so on the plain runner: REGEDIT.EXE and Windows 95's
    # COMCTL32 in C:\WINDOWS where local copies are, and REGEDIT's own key as
    # the reference machine had it. Each is held to its trace, the shots' CRCs
    # and whether SHOTS could write its BMPs masked, and its pixels in the
    # assets tree within budgets (shots.regedit_<mode>, ADR-234).
    # Replaced: what the reference machine had and this one has not, by choice:
    # a printer (R29: Print's own box there, the no-printer box here), a
    # network (R34: Browse for Computer under NoNetHood, ADR-240), and its
    # name, 6 letters there; a message box's place and width (R37, R38, R43;
    # PROVISIONAL: MessageBoxA's layout was fitted to thirteen boxes before
    # them). Export and Import run on the disk whose Recent the reference's
    # was, with its RecentDocs.
    forever95_local_binary(shots_regedit "apps/REGEDIT.EXE" "${regedit_sha256}")
    function(regedit_hold mode run)
        cmake_parse_arguments(HOLD "" "DISK" "SKIP;REPLACE;MASK;REGISTRY" ${ARGN})
        set(disk windows)
        if(HOLD_DISK)
            set(disk ${HOLD_DISK})
        endif()
        set(presets "${CMAKE_SOURCE_DIR}/tests/disks/w95t_regedit_reg.txt")
        foreach(extra IN LISTS HOLD_REGISTRY)
            list(APPEND presets "${CMAKE_SOURCE_DIR}/tests/disks/${extra}")
        endforeach()
        forever95_add_w95t_test(SHOTS${mode} "${shots_id}"
            PIXELS
            SHOTS_RUNS ${run}
            DISK w95t_${disk}
            LOCAL_WINDOWS "apps/REGEDIT.EXE" "${regedit_sha256}"
                          "sys/COMCTL32.DLL"
                          "414ad041beda71f38aadf843b18e994d2a5c1f18d606be4a40c893f971896dca"
            REGISTRY ${presets}
            SKIP ${shots_skip} ${HOLD_SKIP}
            REPLACE ${HOLD_REPLACE}
            MASK "(crc=)0x[0-9A-F]+" "\\1*" "(\\|file=)[01]" "\\1*" ${HOLD_MASK}
            TIMEOUT 150
            LABELS "gui;local")
    endfunction()
    if(NOT shots_regedit STREQUAL "")
        regedit_hold(R run9)
        regedit_hold(R2 run8)
        regedit_hold(R3 run9)
        regedit_hold(R4 run9)
        regedit_hold(R5 run9
            REPLACE "|f=R29|c=#32770|r=92,134,530,448|" "|f=R29|c=#32770|r=126,198,519,324|")
        regedit_hold(R6 run9)
        regedit_hold(R7 run11
            SKIP "\\|shotvi\\|f=R34\\|i=1\\|"
            REPLACE "|typename|len=6" "|typename|len=9"
                    "|shotv|f=R34|found=1|n=2|v=1" "|shotv|f=R34|found=1|n=1|v=1"
                    "|shotvi|f=R34|i=0|s=0x00000062|ch=1|c=1|r=38,0,152,16|tx=Network Neighborhood"
                    "|shotvi|f=R34|i=0|s=0x00000042|ch=1|c=1|r=38,0,42,16|tx=")
        regedit_hold(R8 run11 DISK recent REGISTRY w95t_recent_docs.txt)
        regedit_hold(R9 run11 DISK recent REGISTRY w95t_recent_docs.txt
            REPLACE "|c=#32770|r=123,202,524,321|" "|c=#32770|r=122,202,526,321|")
        regedit_hold(R10 run11)
        regedit_hold(R11 run11)
        regedit_hold(R13 run11
            REPLACE "|f=R43|c=#32770|r=185,202,463,321|" "|f=R43|c=#32770|r=183,202,461,321|")
        regedit_hold(R14 run11)
        # The one under Explorer: REGEDIT's Browse for Computer from Connect,
        # the computer's name typed (R47, R48).
        shots_hold(R12 0 10:14 shots
            LOCAL_WINDOWS "apps/REGEDIT.EXE" "${regedit_sha256}"
                          "sys/COMCTL32.DLL"
                          "414ad041beda71f38aadf843b18e994d2a5c1f18d606be4a40c893f971896dca"
            REGISTRY w95t_shots_reg.txt w95t_regedit_reg.txt)
    endif()

    # Run 12's Paint and WordPad modes (ADR-259): SHOTS12 drives each program
    # at its first start, on copy B's disk with the program in its folder and
    # its DLLs in C:\WINDOWS\SYSTEM, and is held to that mode's trace; its
    # pixels in the assets tree within budgets (shots.paint_<mode>,
    # shots.wordpad_<mode>, ADR-234). They ran under Program Manager, so on the
    # plain runner, but SHOTSPA8, which looks at Explorer's taskbar, under the
    # shell. Copy B's document classes come with each (w95t_copyb_docs_reg.txt).
    # Dropped from the references: Program Manager's icon and the batch's
    # console, which nothing here makes, with their children (ABSENT_WINDOWS).
    # Masked: the shots' CRCs, whether SHOTS could write its BMPs, the laps,
    # the cursor handle MFC writes into its window classes' names, and the
    # minutes and seconds of the time of day.
    set(shots12_id "90f95da806e19b565b08930b27e581e6763cba88c88b1a466bbb2d0056e75a26")
    set(shots12_masks
        "(crc=)0x[0-9A-F]+" "\\1*"
        "(\\|file=)[01]" "\\1*"
        "(\\|lap\\|f=[a-z0-9]+\\|k=[A-Z0-9]*\\|ms=)[0-9]+" "\\1*"
        "(Afx:[0-9a-f]+:)[0-9a-f]+(:[0-9a-f]+:[0-9a-f]+)" "\\1*\\2"
        "(\\|tx=0?8:)[0-9][0-9]:[0-9][0-9]" "\\1*:*")
    function(shots12_hold mode run disk)
        cmake_parse_arguments(HOLD "SHELL" "RTC;UNTIL_LINE" "SKIP;REPLACE;MASK;REGISTRY;LABELS" ${ARGN})
        set(until)
        if(HOLD_UNTIL_LINE)
            set(until UNTIL_LINE "${HOLD_UNTIL_LINE}")
        endif()
        set(shell)
        set(absent ABSENT_WINDOWS tty Progman)
        if(HOLD_SHELL)
            set(shell SHELL)
            set(absent)
        endif()
        set(registry REGISTRY "${CMAKE_SOURCE_DIR}/tests/disks/w95t_copyb_docs_reg.txt")
        foreach(file IN LISTS HOLD_REGISTRY)
            list(APPEND registry "${CMAKE_SOURCE_DIR}/tests/disks/${file}")
        endforeach()
        set(rtc "2026-12-09T08:15:00")
        if(HOLD_RTC)
            set(rtc "${HOLD_RTC}")
        endif()
        forever95_add_w95t_test(SHOTS${mode} "${shots12_id}"
            ${shell}
            PIXELS
            SHOTS_RUNS ${run}
            DISK ${disk}
            ${absent}
            ${registry}
            RTC "${rtc}"
            ${until}
            SKIP ${shots_skip} ${HOLD_SKIP}
            REPLACE ${HOLD_REPLACE}
            MASK ${shots12_masks} ${HOLD_MASK}
            TIMEOUT 300
            LABELS "gui;local;${HOLD_LABELS}")
    endfunction()
    if(mspaint_ready)
        foreach(mode IN ITEMS PA PA2 PA3 PA4)
            shots12_hold(${mode} run12-pm w95t_paint_copyb LABELS mspaint)
        endforeach()
        shots12_hold(PA5 run12-pm w95t_paint_copyb LABELS mspaint)
        shots12_hold(PA6 run12-pm w95t_paint_copyb LABELS mspaint)
        # Replaced: the letter RecentDocs took, which copy B's earlier documents
        # decided.
        shots12_hold(PA7 run12-pm w95t_paint_copyb LABELS mspaint
            REPLACE "|recback|kept=1|new=2|del=2|added=0|" "|recback|kept=1|new=2|del=2|added=1|")
        shots12_hold(PA8 run12-explorer w95t_paint_shell SHELL LABELS mspaint)
    endif()
    if(wordpad_ready)
        shots12_hold(WP run12-pm w95t_wordpad LABELS wordpad)
        # The format bar's faces and the Font box's (WP10-WP12): the reference
        # machine's TrueType faces, which raster faces stand in for here until
        # TrueType (STAND-IN), and so the lists' heights and the sizes; left
        # out, the faces past those both list. Replaced too: the Font box's
        # line for a TrueType face, ours in our words in every build. The Font
        # box lists eight faces here, and with Windows 95's fonts its MS Serif
        # and Symbol too, where Windows 95 listed twelve, Marlett and Wingdings
        # among them; neither lists Terminal, an OEM face WordPad's
        # CF_NOVECTORFONTS leaves out.
        set(wp2_boxfaces "|combo|f=boxfaces|id=1136|found=1|n=8|cur=7|")
        if(FOREVER95_WIN95_FONTS)
            set(wp2_boxfaces "|combo|f=boxfaces|id=1136|found=1|n=10|cur=9|")
        endif()
        shots12_hold(WP2 run12-pm w95t_wordpad LABELS wordpad
            SKIP "\\|comboi\\|f=faces\\|i=[2-9]\\|"
                 "\\|comboi\\|f=boxfaces\\|i=([4-9]|1[0-9])\\|"
            REPLACE "|combo|f=faces|id=165|found=1|n=7|cur=5|" "|combo|f=faces|id=165|found=1|n=3|cur=2|"
                    "|shotz|f=WP10|i=0|c=ComboLBox|p=p|r=48,138,288,245|" "|shotz|f=WP10|i=0|c=ComboLBox|p=p|r=48,138,288,185|"
                    "|shotz|f=WP11|i=0|c=ComboLBox|p=p|r=296,138,346,309|" "|shotz|f=WP11|i=0|c=ComboLBox|p=p|r=296,138,346,314|"
                    "|shotcs|f=WP12|i=23|st=0x50000080|ex=0x00000004|tx=This is a TrueType font." "|shotcs|f=WP12|i=23|st=0x50000080|ex=0x00000004|tx=This face is TrueType."
                    "|combo|f=boxfaces|id=1136|found=1|n=12|cur=10|" "${wp2_boxfaces}")
        # Print Preview's box with no printer (WP17): ours in our words but in
        # the build that carries Windows 95's.
        set(wp3_words)
        if(NOT FOREVER95_WIN95_COMDLG32)
            set(wp3_words REPLACE
                "|len=163|tx=There is no default prin" "|len=148|tx=No printer is the defaul"
                "|tx=There is no default prin" "|tx=No printer is the defaul"
                "|at=24|tx=ter._To install and sele" "|at=24|tx=t._To add one, open the "
                "|at=48|tx=ct a default printer, cl" "|at=48|tx=Start menu, then Setting"
                "|at=72|tx=ick the Start button, po" "|at=72|tx=s, click Printers, and t"
                "|at=96|tx=int to Settings, click P" "|at=96|tx=hen double-click Add Pri"
                "|at=120|tx=rinters, and then double" "|at=120|tx=nter. Then follow its st"
                "|at=144|tx=-click Add Printer." "|at=144|tx=eps.")
        endif()
        shots12_hold(WP3 run12-pm w95t_wordpad LABELS wordpad ${wp3_words})
        # Insert Object lists the classes copy B's registry held (WP27). Left
        # out: Paste Special's entries our OLE does not offer, WordPad's own and
        # the metafile; the Open box's types past ours, the reference machine's
        # converters'; and its folder's contents, copy B's C:\WINDOWS. Replaced:
        # the clipboard's formats; Display As Icon, which waits for
        # OleGetIconOfClass; the counts of what was left out; the Open box's
        # list's scroll bar and type.
        shots12_hold(WP4 run12-pm w95t_wordpad REGISTRY w95t_wordpad_classes_reg.txt
            LABELS wordpad
            SKIP "\\|listi\\|f=pasteas\\|" "\\|comboi\\|f=opentypes\\|" "\\|shotl[it]\\|f=WP29\\|"
            REPLACE "|clip|n=15|" "|clip|n=6|"
                    "|shotcs|f=WP26|i=10|st=0x50010003|" "|shotcs|f=WP26|i=10|st=0x58010003|"
                    "|list|f=pasteas|id=505|found=1|n=4|" "|list|f=pasteas|id=505|found=1|n=2|"
                    "|combo|f=opentypes|id=1136|found=1|n=6|" "|combo|f=opentypes|id=1136|found=1|n=4|"
                    "|shotcs|f=WP29|i=5|st=0x52100247|" "|shotcs|f=WP29|i=5|st=0x52000247|"
                    "|shotcs|f=WP29|i=10|st=0x50010203|ex=0x00000004|tx=Word for Windows 6.0 (*." "|shotcs|f=WP29|i=10|st=0x50010203|ex=0x00000004|tx=Rich Text Format (*.rtf)"
                    "|shotl|f=WP29|l=0|n=17|" "|shotl|f=WP29|l=0|n=3|")
        # Held up to the Save As box (WP32): its first type was the reference
        # machine's Word 6 converter's, so WordPad saved Word 6 there.
        shots12_hold(WP5 run12-pm w95t_wordpad LABELS wordpad
            UNTIL_LINE "SHOTSWP5|shotz|f=WP32|")
        # Held up to its type picked by number, the second, which was rich text
        # there after the Word 6 converter's and is plain text here.
        shots12_hold(WP6 run12-pm w95t_wordpad LABELS wordpad
            UNTIL_LINE "SHOTSWP6|combo|f=savetypes|")
    endif()

    # Program Manager's DDE under the shell (ADR-230): ExitProgman(1) answered
    # and nothing going (Q98PMX); ShowGroup's show commands each bringing the
    # group's window or none (Q98PM3). Windows 95's group window came at the
    # second of CW_USEDEFAULT's places, its first taken by an earlier window of
    # that session, which the runner uses up first (CASCADE, ADR-231). An
    # execute's time is masked: ours waits for CreateGroup's window, as
    # Windows 95's does, a tick longer.
    forever95_add_w95t_test(Q98PMX
        "7290121d28cb918e0d9001adb0aecf3da8adcf48c849498e6516a90cdd08cab7"
        SHELL
        DISK w95t_shell
        SKIP "\\|env2?\\|" "\\|time\\|p=" "\\|ord\\|" "\\|bind\\|"
        TIMEOUT 60
        LABELS gui)
    forever95_add_w95t_test(Q98PM3
        "7290121d28cb918e0d9001adb0aecf3da8adcf48c849498e6516a90cdd08cab7"
        SHELL
        DISK w95t_shell
        CASCADE 1
        SKIP "\\|env2?\\|" "\\|time\\|p=" "\\|ord\\|" "\\|bind\\|"
        MASK "(\\|px\\|c=[a-z0-9]+\\|r=0x[0-9A-F]+\\|le=0x[0-9A-F]+\\|res=0x[0-9A-F]+\\|el=)[0-9]+$"
             "\\1any"
        TIMEOUT 90
        LABELS gui)

    # Change notifications (Q98WAIT, Q98WAIT.EXE /notify, ADR-224): the folders
    # FindFirstChangeNotificationA takes and refuses, its filters, closing
    # watches, which file calls reach which watch, with and without a subtree,
    # on C: and on D:, from another process, and how many changes a signalled
    # watch keeps. Replaced: timeGetTime as Q98WAIT2's; the empty CD-ROM drive
    # E: the reference machine had, whose root Windows 95 watched and which
    # this machine lacks. Masked: how long the probe's quiet windows lasted,
    # and the phases' times; and whether the parent's 10 ms polls saw the
    # child's changes before the child ended, which is the scheduler's call.
    forever95_add_w95t_test(Q98WAIT
        "9fba220e1b8ce4f5e1ad27c8674f1224e3879cf68355053e4c2f3f9c7b6f49e0"
        DISK w95t
        SLAVE_DRIVE flop
        SKIP "\\|env2?\\|" "\\|time\\|p="
        REPLACE "Q98WAIT|bind|found=12|miss=0|first=-"
                "Q98WAIT|bind|found=11|miss=1|first=timeGetTime"
                "Q98WAIT|clk|src=mm" "Q98WAIT|clk|src=tick"
                "Q98WAIT|drive|at=D|cd=E" "Q98WAIT|drive|at=D|cd=-"
                "Q98WAIT|mk|c=cdroot|h=s|e=0|w0=258" "Q98WAIT|mk|c=cdroot|skip=nodrive"
        MASK "(\\|mxw\\|r=[ab]\\|)ms=[0-9]+\\|polls=[0-9]+" "\\1quiet"
             "(\\|kd\\|.*\\|during=)0x[0-9A-F]+" "\\1any"
        TIMEOUT 60
        LABELS win32)

    # WaitForMultipleObjects (Q98WAIT2, Q98WAIT.EXE /waits, ADR-223) on events,
    # mutexes, semaphores, threads, processes and the calling process's and
    # thread's pseudo-handles: counts, bad and repeated handles, waits for any
    # and for all, automatic events taken only when a wait for all has them
    # all, a mutex's owner and its abandonment, a semaphore's counts; then
    # MsgWaitForMultipleObjects and GetQueueStatus, by what input is new to
    # the thread, by mask, from another process and with objects; and a change
    # watch among the objects. Replaced: timeGetTime, which WINMM.DLL has and
    # this kernel does not, among the calls the probe found.
    # Replaced: the last error a MsgWaitForMultipleObjects on 63 handles left at
    # 0 on Windows 95, where every other object it answered for left it alone;
    # one case says nothing of why, so this kernel leaves it alone there too. Replaced: its
    # clock, timeGetTime there and GetTickCount here. Masked: how long a wait
    # that waited took, since Windows 95 rounds a timeout up to its 55 ms grid
    # and this kernel to its 10 ms ticks; and the whole time of mixed_all, whose
    # child Windows 95 had not yet ended, and of the counts' child, which may
    # cross a tick here. A wait that answers at once may cross one of those
    # ticks too: 10 there is read as 0.
    forever95_add_w95t_test(Q98WAIT2
        "9fba220e1b8ce4f5e1ad27c8674f1224e3879cf68355053e4c2f3f9c7b6f49e0"
        DISK w95t
        SKIP "\\|env2?\\|" "\\|time\\|p="
        REPLACE "Q98WAIT2|bind|found=12|miss=0|first=-"
                "Q98WAIT2|bind|found=11|miss=1|first=timeGetTime"
                "Q98WAIT2|clk|src=mm" "Q98WAIT2|clk|src=tick"
                "Q98WAIT2|mw|c=mn63|r=62|e=0|el=0" "Q98WAIT2|mw|c=mn63|r=62|e=k|el=0"
        MASK "(\\|wm\\|c=mixed_all\\|r=0\\|e=k\\|el=)[0-9]+$" "\\1any"
             "(\\|mw\\|c=mn6[345]\\|r=[-0-9]+\\|e=[0-9k]+\\|el=)[0-9]+$" "\\1any"
             "(\\|(wm|mw)\\|c=[a-z0-9_]+\\|r=[-0-9]+\\|e=[0-9k]+\\|el=)1(0)($|\\|)" "\\1\\3\\4"
             "(\\|wm\\|c=[a-z0-9_]+\\|r=[-0-9]+\\|e=[0-9k]+\\|el=)[1-9][0-9]*$" "\\1waited"
             "(\\|mw\\|c=[a-z0-9_]+\\|r=[-0-9]+\\|e=[0-9k]+\\|el=)[1-9][0-9]*\\|" "\\1waited|"
        TIMEOUT 60
        LABELS win32)

    # What REGEDIT and the shell's folders lean on (Q98REG, Q98REG.EXE /reg):
    # LockWindowUpdate, the DCs a lock refuses and lets through, the paint of a
    # locked window and what the unlock owes again; the seven WM_CTLCOLOR
    # answers of DefWindowProcA and DefDlgProcA, with and without DS_3DLOOK,
    # each a system colour's brush; DragQueryFileA, DragQueryPoint and
    # DragFinish on DROPFILES blocks of either layout, in fixed, moveable and
    # shared memory; FindExecutableA(""), on a disk with a COMMAND.COM in
    # C:\WINDOWS, under the reference machine's PATH, with its Folder class's
    # open command. Replaced: the last error a second thread's LockWindowUpdate
    # left, 0 on Windows 95, kept here; and, with its line left out, the paint
    # L owes here under its child once the child shows, where Windows 95 only
    # erases it. Masked: what FillRect answers, a number of no evident meaning
    # there.
    forever95_add_w95t_test(Q98REG
        "78c01b4364256e04770785dc9cc0380fa75809db1a7e37219769e94888313340"
        DISK w95t_command
        REGISTRY "${CMAKE_SOURCE_DIR}/tests/disks/w95t_folder_reg.txt"
        ENVIRONMENT "${CMAKE_SOURCE_DIR}/tests/disks/w95t_path.txt"
        SKIP "\\|env2?\\|" "\\|time\\|p="
             "\\|pt\\|s=made\\|w=L\\|lk=0\\|rp=100,60,140,90\\|"
        REPLACE "Q98REG|lkt|other=0|eo=0|" "Q98REG|lkt|other=0|eo=k|"
                "Q98REG|pts|s=made|n=3|" "Q98REG|pts|s=made|n=4|"
        MASK "(\\|dc\\|.*\\|fr=)-?[0-9]+" "\\1*"
        TIMEOUT 60
        LABELS win32)

    # SHBrowseForFolderA's folder form (Q98BFF, Q98REG.EXE /bff), each case in a
    # child of its own: the box under an owner at 0,0 (twice), 60,40 and
    # 400,300 and with none, its place and the callback's order; the status
    # line set while hidden; BIF_STATUSTEXT with BFFM_ENABLEOK both ways and
    # BFFM_SETSELECTIONA to a folder that is not there and to C:\WINDOWS, the
    # caret's line of parents after each; and OK on C:\W95T selected from
    # BFFM_INITIALIZED: the list's bytes, the display name, iImage and the
    # path. The disk holds the reference machine's folders (w95t_bff).
    # Replaced: how many items the tree held, eight fewer here: the reference
    # machine's D: and E:, Control Panel, Printers, Dial-Up Networking,
    # Network Neighborhood and its desktop's two folders. Masked: the
    # pictures' checksums, held in the assets tree; the last error a
    # cancelled box leaves; the folder's date and time in its list; how long
    # each box was up and each child took. Its pictures, run 11's BF03 and
    # BF04, differ only in the scroll bar's thumb and the line beside My
    # Computer's drives (those eight items), and History's picture of its own
    # there.
    forever95_add_w95t_test(Q98BFF
        "78c01b4364256e04770785dc9cc0380fa75809db1a7e37219769e94888313340"
        DISK w95t_bff
        PIXELS
        SHOTS_RUNS run11-a2
        SKIP "\\|env2?\\|" "\\|time\\|p="
        REPLACE "|bft|k=6|s=up|n=26" "|bft|k=6|s=up|n=18"
                "|bft|k=7|s=selmiss|n=18" "|bft|k=7|s=selmiss|n=10"
                "|bft|k=7|s=selwin|n=35" "|bft|k=7|s=selwin|n=27"
        MASK "(\\|shotw?\\|f=BF0[34]\\|.*crc=)0x[0-9A-F]+" "\\1*"
             "(\\|bfr\\|k=[0-9]+\\|r=0\\|e=)[0-9k]+" "\\1*"
             "(\\|bfr\\|.*\\|el=)[0-9]+" "\\1*"
             "(\\|bfi\\|i=2\\|.*\\|dt=)0x[0-9A-F]+" "\\1*"
             "(\\|kid\\|.*\\|el=)[0-9]+" "\\1*"
        TIMEOUT 120
        LABELS win32)

    # The old-style Open box (Q93OPEN, Q93WRAR.EXE /oldopen), COMDLG32.DLL's in
    # ring 3 (ADR-209): WinRAR's template with its hook, a folder opened, OK and
    # Cancel, and the standard template with a hook. Left out: the WM_PARENTNOTIFY
    # of the N&etwork... button Windows 95 adds after WM_INITDIALOG on the
    # reference machine, which has a network, so every later message's index
    # too; this machine has none, and the box adds no such button. Masked: the
    # font's and the windows' handles, and the pictures' CRCs.
    forever95_add_w95t_test(Q93OPEN
        "893d79e13e07e82644cb84fe9b6f28e72dfdd5b18e474d0ea5927b5fb1ccad31"
        DISK w95t
        SKIP "\\|env2?\\|" "\\|m=PARENTNOTIFY\\|"
        MASK "(\\|i=)[0-9]+(\\|[ml]=)" "\\1*\\2"
             "((SETFONT|SETFOCUS|KILLFOCUS)\\|w=)0x[0-9A-F]+" "\\1*"
             "(\\|shot\\|f=[a-z]+\\|)file=[01]\\|crc=0x[0-9A-F]+" "\\1*"
             "(\\|shotw\\|f=[a-z]+\\|c=[^|]+\\|r=[0-9,]+\\|crc=)0x[0-9A-F]+" "\\1*"
        TIMEOUT 60
        LABELS win32)

    # The nine Unicode forms of COMDLG32 (Q99WFORM, Q99CDLG2.EXE /wforms), in
    # a child: Windows 95's stubs, each answering 0 with the last error and
    # the structure untouched and CommDlgExtendedError 2. Replaced: the
    # reference machine's Recent folder and Explorer keys, which a fresh disk
    # and registry lack. Masked: the times.
    forever95_add_w95t_test(Q99WFORM
        "8b3ade04bea4afff7a4520c9e3cfbd65e5169ccb0387337f5f6797a4b9cce0c3"
        DISK w95t
        SKIP "\\|env2?\\|"
        REPLACE "Q99WFORM|recent|n=1|over=0" "Q99WFORM|recent|n=0|over=0"
                "|docs|f=start|k=docs|had=1|n=2|over=0" "|docs|f=start|k=docs|had=0|n=0|over=0"
                "|regw|when=before|xs=13|xv=2|ss=6|rv=2" "|regw|when=before|xs=-1|xv=-1|ss=-1|rv=-1"
                "|regw|when=after|xs=13|xv=2|ss=6|rv=2" "|regw|when=after|xs=-1|xv=-1|ss=-1|rv=-1"
        MASK "(\\|time\\|p=[a-z0-9]+\\|ms=)[0-9]+" "\\1*"
        TIMEOUT 60
        LABELS win32)

    # The Explorer-style Open and Save As boxes (Q86CDLG, Q86CDLG.EXE alone):
    # with a hook, an owner and without, the hook's every message, the CDN_
    # order, the CDM_ answers, a selection, a type change, Help, two folder
    # changes and CDN_FILEOK refused once; then Notepad's own flags.
    forever95_add_w95t_test(Q86CDLG
        "eddebcff466b86ab9fe7ad9af9ab9dbcacd38928c5702bc3ec89ffb2d0a75a87"
        DISK w95t_shell
        SKIP "\\|env2?\\|"
        REPLACE "Q86CDLG|recent|n=1|over=0" "Q86CDLG|recent|n=0|over=0"
                "|docs|f=start|had=1|n=2|over=0" "|docs|f=start|had=0|n=0|over=0"
                "|regw|when=before|xs=13|xv=2|ss=6|rv=2" "|regw|when=before|xs=-1|xv=-1|ss=-1|rv=-1"
                "|regw|when=after|xs=13|xv=2|ss=6|rv=2" "|regw|when=after|xs=0|xv=0|ss=-1|rv=-1"
                "|docs|f=s1|added=1|chg=1" "|docs|f=s1|made=1|del=1"
        MASK "(\\|(hk|hki|hkn|hkx|hky|hkr|fr|own)\\|c=[a-z0-9]+\\|i=)[0-9]+" "\\1*"
             "(\\|m=NCACTIVATE\\|w=[01]\\|l=)[0-9]+" "\\1*"
             "(\\|m=WINDOWPOSCHANGING\\|pos=0,0\\|size=0,[0-9]+\\|fl=)0x0000000[04]" "\\1*"
             "(\\|name\\|f=[a-z0-9]+\\|r=)[0-9]+" "\\1*"
             "(\\|ctls\\|f=[a-z0-9]+\\|ok=)[0-9]+\\|nm=[0-9]+\\|hide=[0-9]+\\|ext=[0-9]+" "\\1*"
             "(\\|hkr\\|c=[a-z0-9]+\\|i=\\*\\|m=FILEOK\\|w=0x00000000\\|l=)0x[0-9A-F]+" "\\1*"
             "(\\|ret\\|f=[a-z0-9]+\\|.*\\|ht=)[0-9]+" "\\1*"
             "(\\|shot\\|f=CD[0-9]+\\|)file=[01]\\|crc=0x[0-9A-F]+" "\\1*"
             "(\\|shotw\\|f=CD[0-9]+\\|c=[^|]+\\|r=[0-9,]+\\|crc=)0x[0-9A-F]+" "\\1*"
             "(\\|time\\|p=[a-z0-9]+\\|ms=)[0-9]+" "\\1*"
        TIMEOUT 60
        LABELS win32)

    # Notepad's own Open and Save As (Q99CDLG3, Q99CDLG2.EXE /notepad; its
    # NOTEPAD.EXE a local file): each path typed into the box, OK, and
    # Notepad's title after, its file's name as the shell shows it; Save As
    # with a long name and with none, the default extension added; Recent's
    # shortcuts for the registered types. Replaced: the place Notepad opened
    # at in the reference's session, and so its boxes'; the registry and
    # Recent of a machine that had been used, where README.TXT's shortcut was
    # there before the run. Left out: RecentDocs' values.
    forever95_add_w95t_test(Q99CDLG3
        "8b3ade04bea4afff7a4520c9e3cfbd65e5169ccb0387337f5f6797a4b9cce0c3"
        DISK w95t_shell
        LOCAL_WINDOWS "NOTEPAD.EXE" "6bcd5e9cbe1605fa2f36ad0f5a6d65bff016c52806afa44adde7d0932839b324"
        SKIP "\\|env2?\\|" "\\|docs\\|" "\\|rec\\|f=npx\\|del=1\\|n=10\\|t0=Readme\\.lnk$"
        REPLACE "Q99CDLG3|recent|n=1|over=0" "Q99CDLG3|recent|n=0|over=0"
                "|regw|when=before|xs=13|xv=2|ss=6|rv=2" "|regw|when=before|xs=-1|xv=-1|ss=-1|rv=-1"
                "|regw|when=after|xs=13|xv=2|ss=6|rv=2" "|regw|when=after|xs=0|xv=0|ss=-1|rv=-1"
                "|rc=8,42,434,306|" "|rc=26,64,452,328|"
        MASK "(\\|time\\|p=[a-zA-Z0-9]+\\|ms=)[0-9]+" "\\1*"
        TIMEOUT 120
        LABELS "win32;local")



    # Q86RISK, the boxes a program could hang in, each run by a child of its
    # own (Q86CDLG.EXE /risk): the old-style Open box with a hook, ChooseColorA
    # folded and opened, ChooseFontA with its effects. Held up to the print
    # boxes, which found the reference machine's printer where this machine has
    # none (Q86BARE and Q99BARE2 hold PrintDlgA and PageSetupDlgA without one).
    # Replaced, as the reference machine's own: its drives D: and E: and its
    # network, whose Network... button the old box adds; its TrueType faces
    # other than the three raster faces stand in for until TrueType, MS Serif,
    # Modern and MS Sans Serif's sizes past 12, which our font table has not;
    # the registry and Recent of a machine that had been used. Left out: the
    # lists' items drawn and told deleted where the lists differ so, and one
    # family told deleted as the Font box fills its list there, which ours
    # never does; the styles' items' fonts, which a program cannot read there
    # and can here, in its own heap; the old box's WM_GETFONT as it measures
    # its first row, which the 16-bit box asks once a Windows session (run 9's
    # first box was this one; Q93OPEN's boxes, later in theirs, ask nothing).
    # Masked: the timer ticks, the pictures and the times.
    if(FOREVER95_WIN95_FONTS)
        set(q86risk_fonts "|cbn|f=r40|id=1136|n=14|sel=6|" "|cbn|f=r40|id=1136|n=11|sel=4|")
    else()
        set(q86risk_fonts "|cbn|f=r40|id=1136|n=14|sel=6|" "|cbn|f=r40|id=1136|n=9|sel=4|"
                          "|cbn|f=r40|id=1138|n=6|" "|cbn|f=r40|id=1138|n=3|")
    endif()
    forever95_add_w95t_test(Q86RISK
        "eddebcff466b86ab9fe7ad9af9ab9dbcacd38928c5702bc3ec89ffb2d0a75a87"
        DISK w95t_shell
        UNTIL_LINE "Q86RISK|kidgo|f=r5|"
        SKIP "\\|env2?\\|"
             "\\|hk\\|c=r1\\|i=[0-9]+\\|m=PARENTNOTIFY\\|w=0x00000001\\|"
             "\\|hk\\|c=r1\\|i=2\\|m=GETFONT\\|"
             "\\|hk\\|c=r1\\|i=[0-9]+\\|m=0x0000002D\\|w=0x00000471\\|"
             "\\|hk\\|c=r4\\|i=[0-9]+\\|m=0x0000002[BD]\\|w=0x0000047[02]\\|"
             "\\|cbi\\|f=r10\\|id=1137\\|i=[12]\\|"
             "\\|cbi\\|f=r40\\|id=1136\\|"
             "\\|cbi\\|f=r40\\|id=1138\\|i=[345]\\|"
             "\\|cbd\\|f=r40\\|id=1137\\|"
             "\\|ctl\\|f=r10\\|d=0\\|i=12\\|c=Button\\|id=1037\\|"
             "\\|cts\\|f=r10\\|d=0\\|i=12\\|.*\\|t0=N&etwork"
             "\\|docs\\|"
        REPLACE "Q86RISK|recent|n=1|over=0" "Q86RISK|recent|n=0|over=0"
                "|regw|when=before|xs=13|xv=2|ss=6|rv=2" "|regw|when=before|xs=-1|xv=-1|ss=-1|rv=-1"
                "|cbn|f=r10|id=1137|n=3|" "|cbn|f=r10|id=1137|n=1|"
                "|ctl|f=r10|d=0|i=13|" "|ctl|f=r10|d=0|i=12|"
                "|cts|f=r10|d=0|i=13|" "|cts|f=r10|d=0|i=12|"
                "|ctl|f=r10|d=0|i=14|" "|ctl|f=r10|d=0|i=13|"
                "|cts|f=r10|d=0|i=14|" "|cts|f=r10|d=0|i=13|"
                ${q86risk_fonts}
        MASK "(\\|(hk|hki|hkn|hkx|hky|hkr|fr|own)\\|c=[a-z0-9]+\\|i=)[0-9]+" "\\1*"
             "(\\|m=NCACTIVATE\\|w=[01]\\|l=)[0-9]+" "\\1*"
             "(\\|kret\\|f=[a-z0-9]+\\|.*\\|ht=)[0-9]+(\\|gd=[0-9]+\\|nz=)[0-9]+" "\\1*\\2*"
             "(\\|shot\\|f=[A-Z0-9]+\\|)file=[01]\\|crc=0x[0-9A-F]+" "\\1*"
             "(\\|shotw\\|f=[A-Z0-9]+\\|c=[^|]+\\|r=[0-9,]+\\|crc=)0x[0-9A-F]+" "\\1*"
             "(\\|time\\|p=[a-zA-Z0-9]+\\|ms=)[0-9]+" "\\1*"
        TIMEOUT 120
        LABELS win32)

    # The old-style Open box (Q99OPEN.EXE): its lists, the names it shows and
    # picks, folders opened and lpstrInitialDir in each spelling (Q99OPEN2); a
    # template handed over as a handle of each kind (Q99OPEN4). Held up to the
    # cases this machine cannot run as the reference ran them: its prompts,
    # whose words are others here (queued), and a drive with no disc. Replaced:
    # the reference's D: and E:, and the Network... button its network gave the
    # box; Recent of a machine that had been used. Masked: the last error a box
    # leaves when cancelled, 18 there from its last folder's listing and 0
    # here, where Q93OPEN's boxes, which differ only in their flags, measured 0
    # (PROVISIONAL); the probe's text drawn in our MS Sans Serif, whose
    # capitals are Wine's clone's; the timer ticks, the pictures and the times.
    set(q99open_replace
        "|drives|mask=0x0000001C|d=D|e=E|u=F" "|drives|mask=0x00000004|d=-|e=-|u=D"
        "|recent|n=1|over=0" "|recent|n=0|over=0"
        "|n=3|sel=0|t=c: " "|n=1|sel=0|t=c: ")
    set(q99open_masks
        "(\\|(hk|hki|hkn|hkx|hky|hkr|fr|own)\\|c=[a-z0-9]+\\|i=)[0-9]+" "\\1*"
        "(\\|m=NCACTIVATE\\|w=[01]\\|l=)[0-9]+" "\\1*"
        "(\\|ret\\|c=[a-z0-9]+\\|r=0\\|err=)(18|0)\\|" "\\1*|"
        "(\\|inkc?\\|c=[a-z0-9]+\\|i=[0-9]+\\|.*\\|crc=)0x[0-9A-F]+" "\\1*"
        "(\\|shot\\|f=[A-Z0-9]+\\|)file=[01]\\|crc=0x[0-9A-F]+" "\\1*"
        "(\\|shotw\\|f=[A-Z0-9]+\\|c=[^|]+\\|r=[0-9,]+\\|crc=)0x[0-9A-F]+" "\\1*"
        "(\\|time\\|c=[a-z0-9]+\\|ms=)[0-9]+" "\\1*"
        "(\\|pd=)(D:.*|-)$" "\\1*")
    forever95_add_w95t_test(Q99OPEN2
        "f361b9100efa13f37fb0ea2071f3ef8a6dbe531fd1c5b19d7b9c9c35907ea951"
        DISK w95t_cdlg
        UNTIL_LINE "Q99OPEN2|case|c=fme|"
        SKIP "\\|env2?\\|" "\\|docs\\|" "\\|ctl\\|c=[a-z0-9]+\\|id=1037\\|"
        REPLACE ${q99open_replace}
        MASK ${q99open_masks}
        TIMEOUT 120
        LABELS win32)
    forever95_add_w95t_test(Q99OPEN4
        "f361b9100efa13f37fb0ea2071f3ef8a6dbe531fd1c5b19d7b9c9c35907ea951"
        DISK w95t_cdlg
        UNTIL_LINE "|c=e2|"
        SKIP "\\|env2?\\|" "\\|docs\\|" "\\|ctl\\|c=[a-z0-9]+\\|id=1037\\|"
        REPLACE ${q99open_replace}
        MASK ${q99open_masks}
        TIMEOUT 120
        LABELS win32)

    # ChooseColorA and ChooseFontA (Q99COLOR, Q99CDLG2.EXE /colors): the basic
    # colours' focus moved by the arrows, Define Custom Colors, the numbers
    # typed and Add to Custom Colors; a font chosen, CF_LIMITSIZE's sizes and
    # its refusal, CF_TTONLY and CF_FIXEDPITCHONLY. Replaced: CF_TTONLY's list,
    # the reference machine's six TrueType faces where ours has the three that
    # raster faces stand in for until TrueType (the faces themselves left out);
    # the size refusal's words, ours in every build; the registry and Recent of
    # a machine that had been used. Masked: the stack address COLOROKSTRING
    # names, the probe's timer ticks, the pictures and the times.
    set(q99color_words
        "|n=37|t0=Size must be between 8 a" "|n=40|t0=A size must be from 8 to"
        "|p=1|t1=nd 12 points." "|p=1|t1= 12 points only.")
    forever95_add_w95t_test(Q99COLOR
        "8b3ade04bea4afff7a4520c9e3cfbd65e5169ccb0387337f5f6797a4b9cce0c3"
        DISK w95t_cdlg
        SKIP "\\|env2?\\|" "\\|docs\\|"
             "\\|cbi\\|f=c[56]\\|id=1136\\|i=[0-9]+\\|d=0x00002004\\|"
        REPLACE "Q99COLOR|recent|n=1|over=0" "Q99COLOR|recent|n=0|over=0"
                "|regw|when=before|xs=13|xv=2|ss=6|rv=2" "|regw|when=before|xs=-1|xv=-1|ss=-1|rv=-1"
                "|regw|when=after|xs=13|xv=2|ss=6|rv=2" "|regw|when=after|xs=-1|xv=-1|ss=-1|rv=-1"
                "|cbn|f=c5|id=1136|n=6|" "|cbn|f=c5|id=1136|n=3|"
                ${q99color_words}
        MASK "(\\|(hk|hki|hkn|hkx|hky|hkr|hkt|fr|own)\\|c=[a-z0-9]+\\|i=)[0-9]+" "\\1*"
             "(\\|m=NCACTIVATE\\|w=[01]\\|l=)[0-9]+" "\\1*"
             "(\\|hkr\\|c=[a-z0-9]+\\|i=\\*\\|m=COLOROK\\|w=0x00000000\\|l=)0x[0-9A-F]+" "\\1*"
             "(\\|kret\\|f=[a-z0-9]+\\|.*\\|ht=)[0-9]+" "\\1*"
             "(\\|shot\\|f=Q99C[0-9]+\\|)file=[01]\\|crc=0x[0-9A-F]+" "\\1*"
             "(\\|shotw\\|f=Q99C[0-9]+\\|c=[^|]+\\|r=[0-9,]+\\|crc=)0x[0-9A-F]+" "\\1*"
             "(\\|time\\|p=[a-z0-9]+\\|ms=)[0-9]+" "\\1*"
        TIMEOUT 90
        LABELS win32)

    # The Explorer box's rules (Q99CDLG2, Q99CDLG2.EXE /rules1): Look In
    # through every place, My Computer and the Desktop with their CDM_
    # answers, and the default extension under each kind of filter, a type
    # change, NULL and "", a trailing dot and an unknown extension. Replaced:
    # how many items the Desktop and My Computer held, and the registry and
    # Recent of a machine that had been used. Left out: the views' items in
    # Look In's walk, which were the reference's own C:\, D: and E:, and the
    # Desktop's Network Neighborhood, My Briefcase and Online Services, which
    # our shell does not show; RecentDocs' values. Masked: the probe's timer
    # ticks, the pictures and the times.
    forever95_add_w95t_test(Q99CDLG2
        "8b3ade04bea4afff7a4520c9e3cfbd65e5169ccb0387337f5f6797a4b9cce0c3"
        DISK w95t_cdlg
        SKIP "\\|env2?\\|" "\\|docs\\|" "\\|lv[ni]\\|f=lk\\|"
        REPLACE "Q99CDLG2|recent|n=1|over=0" "Q99CDLG2|recent|n=0|over=0"
                "|regw|when=before|xs=13|xv=2|ss=6|rv=2" "|regw|when=before|xs=-1|xv=-1|ss=-1|rv=-1"
                "|regw|when=after|xs=13|xv=2|ss=6|rv=2" "|regw|when=after|xs=0|xv=0|ss=-1|rv=-1"
                "|sel|f=lk|nm=My Computer|lv=set|i=0|cnt=4|" "|sel|f=lk|nm=My Computer|lv=set|i=0|cnt=1|"
                "|sel|f=lk|nm=(C:)|lv=set|i=0|cnt=3|" "|sel|f=lk|nm=(C:)|lv=set|i=0|cnt=1|"
        MASK "(\\|(hk|hki|hkn|hkx|hky|hkr|hkt|fr|own)\\|c=[a-z0-9]+\\|i=)[0-9]+" "\\1*"
             "(\\|m=NCACTIVATE\\|w=[01]\\|l=)[0-9]+" "\\1*"
             "(\\|m=WINDOWPOSCHANGING\\|pos=0,0\\|size=[0-9]+,[0-9]+\\|fl=)0x0000000[04]" "\\1*"
             "(\\|name\\|f=[a-z0-9]+\\|r=)[0-9]+" "\\1*"
             "(\\|hkr\\|c=[a-z0-9]+\\|i=\\*\\|m=FILEOK\\|w=0x00000000\\|l=)0x[0-9A-F]+" "\\1*"
             "(\\|ret\\|f=[a-z0-9]+\\|.*\\|ht=)[0-9]+" "\\1*"
             "(\\|shot\\|f=Q99R[0-9]+\\|)file=[01]\\|crc=0x[0-9A-F]+" "\\1*"
             "(\\|shotw\\|f=Q99R[0-9]+\\|c=[^|]+\\|r=[0-9,]+\\|crc=)0x[0-9A-F]+" "\\1*"
             "(\\|time\\|p=[a-z0-9]+\\|ms=)[0-9]+" "\\1*"
        TIMEOUT 90
        LABELS win32)

    # The Explorer box's keys (Q99KEYS, Q99CDLG2.EXE /keys): Tab through every
    # control, the mnemonics, a folder typed, Backspace, the arrows, Home and
    # End, Enter on a folder, F2, Delete through SHELL32's box, F5, the
    # type-ahead and Shift+F10's context menu. Left out: the delete box's
    # statics' words, ours or Windows 95's (its controls, places and
    # visibility are held), and RecentDocs' values. Replaced: the registry and
    # Recent of a machine that had been used. Masked: the context menu's rows
    # with nothing behind them yet, grayed as our shell grays them; the
    # probe's timer ticks and its count of paint and pointer messages, the
    # pictures and the times.
    forever95_add_w95t_test(Q99KEYS
        "8b3ade04bea4afff7a4520c9e3cfbd65e5169ccb0387337f5f6797a4b9cce0c3"
        DISK w95t_cdlg
        SKIP "\\|env2?\\|" "\\|docs\\|" "\\|tx\\|f=k1d\\|" "\\|cts\\|f=k1d\\|d=0\\|i=[4-9]\\|"
        REPLACE "Q99KEYS|recent|n=1|over=0" "Q99KEYS|recent|n=0|over=0"
                "|regw|when=before|xs=13|xv=2|ss=6|rv=2" "|regw|when=before|xs=-1|xv=-1|ss=-1|rv=-1"
                "|regw|when=after|xs=13|xv=2|ss=6|rv=2" "|regw|when=after|xs=-1|xv=-1|ss=-1|rv=-1"
        MASK "(\\|(hk|hki|hkn|hkx|hky|hkr|hkt|fr|own)\\|c=[a-z0-9]+\\|i=)[0-9]+" "\\1*"
             "(\\|m=NCACTIVATE\\|w=[01]\\|l=)[0-9]+" "\\1*"
             "(\\|m=WINDOWPOSCHANGING\\|pos=0,0\\|size=[0-9]+,[0-9]+\\|fl=)0x0000000[04]" "\\1*"
             "(\\|name\\|f=[a-z0-9]+\\|r=)[0-9]+" "\\1*"
             "(\\|ret\\|f=[a-z0-9]+\\|.*\\|ht=)[0-9]+" "\\1*"
             "(\\|keys\\|f=k1\\|watch=0\\|stray=0\\|nz=)[0-9]+" "\\1*"
             "(\\|shot\\|f=Q99K[0-9]+\\|)file=[01]\\|crc=0x[0-9A-F]+" "\\1*"
             "(\\|shotw\\|f=Q99K[0-9]+\\|c=[^|]+\\|r=[0-9,]+\\|crc=)0x[0-9A-F]+" "\\1*"
             "(\\|time\\|p=[a-z0-9]+\\|ms=)[0-9]+" "\\1*"
             "(\\|shotmi\\|f=Q99K03\\|m=0\\|i=[0-9]+\\|r=[0-9,]+\\|how=2\\|st=)0x[0-9A-F]+(\\|tx=(&Print|Op&en With\\.\\.\\.|&Quick View|Se&nd To|Cu&t|&Copy|Create &Shortcut|P&roperties)$)"
             "\\1*\\2"
        TIMEOUT 90
        LABELS win32)

    # Look In's and Files of type's keys (Q99KEYS2, Q99CDLG2.EXE /lookkeys):
    # Up and Down with each list up and down, F4 from either, Enter, a path
    # and a pattern typed; held until "d:" is typed, which went to the
    # reference machine's second disk. Left out: RecentDocs' values. Replaced:
    # the registry and Recent of a machine that had been used. Masked: the
    # probe's timer ticks, the pictures and the times.
    forever95_add_w95t_test(Q99KEYS2
        "8b3ade04bea4afff7a4520c9e3cfbd65e5169ccb0387337f5f6797a4b9cce0c3"
        DISK w95t_cdlg
        UNTIL_LINE "Q99KEYS2|key|f=k2|k=enter-d"
        SKIP "\\|env2?\\|" "\\|docs\\|"
        REPLACE "Q99KEYS2|recent|n=1|over=0" "Q99KEYS2|recent|n=0|over=0"
                "|regw|when=before|xs=13|xv=2|ss=6|rv=2" "|regw|when=before|xs=-1|xv=-1|ss=-1|rv=-1"
        MASK "(\\|(hk|hki|hkn|hkx|hky|hkr|hkt|fr|own)\\|c=[a-z0-9]+\\|i=)[0-9]+" "\\1*"
             "(\\|m=NCACTIVATE\\|w=[01]\\|l=)[0-9]+" "\\1*"
             "(\\|m=WINDOWPOSCHANGING\\|pos=0,0\\|size=[0-9]+,[0-9]+\\|fl=)0x0000000[04]" "\\1*"
             "(\\|name\\|f=[a-z0-9]+\\|r=)[0-9]+" "\\1*"
             "(\\|shot\\|f=Q99L[0-9]+\\|)file=[01]\\|crc=0x[0-9A-F]+" "\\1*"
             "(\\|shotw\\|f=Q99L[0-9]+\\|c=[^|]+\\|r=[0-9,]+\\|crc=)0x[0-9A-F]+" "\\1*"
             "(\\|time\\|p=[a-z0-9]+\\|ms=)[0-9]+" "\\1*"
        TIMEOUT 90
        LABELS win32)

    # The Explorer box with the caller's template and with more than one name
    # (Q86TMPL, Q86CDLG.EXE /tmpl): REGEDIT's Export template with and without
    # its stc32 static, multiple selection, a typed path, a folder typed, the
    # read-only box, and the default extension. Replaced: the registry and
    # Recent of a machine that had been used. Left out: RecentDocs' values.
    # Masked: the flags of the SetWindowPos that sizes the hook's dialog,
    # whose HWND_BOTTOM we do not tell a child (PROVISIONAL); the stack
    # addresses Windows 95 answered, the probe's timer ticks and its count of
    # paint and pointer messages, the pictures and the times.
    forever95_add_w95t_test(Q86TMPL
        "eddebcff466b86ab9fe7ad9af9ab9dbcacd38928c5702bc3ec89ffb2d0a75a87"
        DISK w95t_shell
        SKIP "\\|env2?\\|" "\\|docs\\|"
        REPLACE "Q86TMPL|recent|n=1|over=0" "Q86TMPL|recent|n=0|over=0"
                "|regw|when=before|xs=13|xv=2|ss=6|rv=2" "|regw|when=before|xs=-1|xv=-1|ss=-1|rv=-1"
                "|regw|when=after|xs=13|xv=2|ss=6|rv=2" "|regw|when=after|xs=0|xv=0|ss=-1|rv=-1"
        MASK "(\\|(hk|hki|hkn|hkx|hky|hkr|hkf|fr|own)\\|c=[a-z0-9]+\\|i=)[0-9]+" "\\1*"
             "(\\|m=NCACTIVATE\\|w=[01]\\|l=)[0-9]+" "\\1*"
             "(\\|m=WINDOWPOSCHANGING\\|pos=0,0\\|size=[0-9]+,[0-9]+\\|fl=)0x0000000[04]" "\\1*"
             "(\\|name\\|f=[a-z0-9]+\\|r=)[0-9]+" "\\1*"
             "(\\|hkr\\|c=[a-z0-9]+\\|i=\\*\\|m=FILEOK\\|w=0x00000000\\|l=)0x[0-9A-F]+" "\\1*"
             "(\\|ret\\|f=[a-z0-9]+\\|.*\\|ht=)[0-9]+(\\|gd=[0-9]+\\|nz=)[0-9]+" "\\1*\\2*"
             "(\\|shot\\|f=CD[0-9A-Z]+\\|)file=[01]\\|crc=0x[0-9A-F]+" "\\1*"
             "(\\|shotw\\|f=CD[0-9A-Z]+\\|c=[^|]+\\|r=[0-9,]+\\|crc=)0x[0-9A-F]+" "\\1*"
             "(\\|time\\|p=[a-z0-9]+\\|ms=)[0-9]+" "\\1*"
        TIMEOUT 60
        LABELS win32)

    # The Explorer box's Look In and the print boxes with no printer (Q86BARE,
    # Q86CDLG.EXE /bare), under the shell, as copy B ran under Explorer: Look
    # In dropped and closed on its own folder, the box opened at C:\, and
    # PrintDlgA's and PageSetupDlgA's refusals. Replaced: the no-printer box's
    # words, ours where Windows 95's are, but in a build that carries its own;
    # the registry and Recent of a machine that had been used. Left out: the
    # reference's own C:\, which held other folders. Masked: the probe's timer
    # ticks and its count of paint and pointer messages, the pictures and the
    # times.
    set(q86bare_words)
    if(NOT FOREVER95_WIN95_COMDLG32)
        set(q86bare_words
            "|n=163|t0=There is no default prin" "|n=148|t0=No printer is the defaul"
            "|t1=ter.?To install and sele|t2=ct a default printer, cl|t3=ick the Start button, po"
            "|t1=t.?To add one, open the |t2=Start menu, then Setting|t3=s, click Printers, and t"
            "|t1=int to Settings, click P|t2=rinters, and then double|t3=-click Add Printer."
            "|t1=hen double-click Add Pri|t2=nter. Then follow its st|t3=eps.")
    endif()
    forever95_add_w95t_test(Q86BARE
        "eddebcff466b86ab9fe7ad9af9ab9dbcacd38928c5702bc3ec89ffb2d0a75a87"
        SHELL
        DISK w95t_shell
        SKIP "\\|env2?\\|" "\\|docs\\|" "\\|lv[ni]\\|f=lr\\|"
        REPLACE "Q86BARE|recent|n=2|over=0" "Q86BARE|recent|n=0|over=0"
                "|regw|when=before|xs=13|xv=2|ss=5|rv=3" "|regw|when=before|xs=-1|xv=-1|ss=-1|rv=-1"
                "|regw|when=after|xs=13|xv=2|ss=5|rv=3" "|regw|when=after|xs=-1|xv=-1|ss=-1|rv=-1"
                ${q86bare_words}
        MASK "(\\|(hk|hki|hkn|hkx|hky|hkr|hkf|fr|own)\\|c=[a-z0-9]+\\|i=)[0-9]+" "\\1*"
             "(\\|m=NCACTIVATE\\|w=[01]\\|l=)[0-9]+" "\\1*"
             "(\\|m=WINDOWPOSCHANGING\\|pos=0,0\\|size=[0-9]+,[0-9]+\\|fl=)0x0000000[04]" "\\1*"
             "(\\|k?ret\\|f=[a-zA-Z0-9]+\\|.*\\|ht=)[0-9]+(\\|gd=[0-9]+\\|nz=)[0-9]+" "\\1*\\2*"
             "(\\|shot\\|f=CD[0-9A-Z]+\\|)file=[01]\\|crc=0x[0-9A-F]+" "\\1*"
             "(\\|shotw\\|f=CD[0-9A-Z]+\\|c=[^|]+\\|r=[0-9,]+\\|crc=)0x[0-9A-F]+" "\\1*"
             "(\\|time\\|p=[a-zA-Z0-9]+\\|ms=)[0-9]+" "\\1*"
        TIMEOUT 60
        LABELS win32)

    # The Explorer box's flags (Q99FLAGS, Q99CDLG2.EXE /flags): the read-only
    # box in a Save As, shortcuts typed and chosen with and without
    # OFN_NODEREFERENCELINKS, an invalid name with and without OFN_NOVALIDATE,
    # the test file a Save As makes, lpstrInitialDir NULL with and without a
    # path in lpstrFile, and the filters missing, custom or past the end. On
    # the shell's disk with a shortcut to a stand-in Notepad where Windows
    # 95's Start menu keeps it. Replaced: the invalid name's words, ours where
    # Windows 95's are, but in a build that carries its own; the registry and
    # Recent of a machine that had been used. Left out: RecentDocs' values,
    # which the reference machine had and the disk has not. Masked: the
    # probe's timer ticks, the pictures and the times.
    set(q99flags_words)
    if(NOT FOREVER95_WIN95_COMDLG32)
        set(q99flags_words
            "|n=43|t0=c:\\w95t\\q99\\a<b?This fil" "|n=40|t0=c:\\w95t\\q99\\a<b?The name"
            "|p=1|t1=ename is not valid." "|p=1|t1= is not allowed.")
    endif()
    forever95_add_w95t_test(Q99FLAGS
        "8b3ade04bea4afff7a4520c9e3cfbd65e5169ccb0387337f5f6797a4b9cce0c3"
        DISK w95t_cdlg
        SKIP "\\|env2?\\|" "\\|docs\\|"
        REPLACE "Q99FLAGS|recent|n=1|over=0" "Q99FLAGS|recent|n=0|over=0"
                "|regw|when=before|xs=13|xv=2|ss=6|rv=2" "|regw|when=before|xs=-1|xv=-1|ss=-1|rv=-1"
                "|regw|when=after|xs=13|xv=2|ss=6|rv=2" "|regw|when=after|xs=0|xv=0|ss=-1|rv=-1"
                ${q99flags_words}
        MASK "(\\|(hk|hki|hkn|hkx|hky|hkr|hkt|fr|own)\\|c=[a-z0-9]+\\|i=)[0-9]+" "\\1*"
             "(\\|m=NCACTIVATE\\|w=[01]\\|l=)[0-9]+" "\\1*"
             "(\\|m=WINDOWPOSCHANGING\\|pos=0,0\\|size=[0-9]+,[0-9]+\\|fl=)0x0000000[04]" "\\1*"
             "(\\|name\\|f=[a-z0-9]+\\|r=)[0-9]+" "\\1*"
             "(\\|hkr\\|c=[a-z0-9]+\\|i=\\*\\|m=FILEOK\\|w=0x00000000\\|l=)0x[0-9A-F]+" "\\1*"
             "(\\|ret\\|f=[a-z0-9]+\\|.*\\|ht=)[0-9]+" "\\1*"
             "(\\|shot\\|f=Q99F[0-9]+\\|)file=[01]\\|crc=0x[0-9A-F]+" "\\1*"
             "(\\|shotw\\|f=Q99F[0-9]+\\|c=[^|]+\\|r=[0-9,]+\\|crc=)0x[0-9A-F]+" "\\1*"
             "(\\|time\\|p=[a-z0-9]+\\|ms=)[0-9]+" "\\1*"
        TIMEOUT 90
        LABELS win32)

    # The Explorer box's prompts (Q86ERR): a file or a folder missing, a file to
    # make, one to replace, one another holder keeps, a buffer too small, and
    # the arguments refused. Replaced: the prompts' words, ours where Windows
    # 95's are, but in a build that carries its own; the create prompt's place,
    # whose widest line is its path, and with Windows 95's words the missing
    # file's too: our centring puts them 2 pixels left, and that one's OK a
    # pixel right (PROVISIONAL, B7); the registry and Recent of a machine that
    # had been used, which the shell runner's disk is not. Masked: the stack
    # addresses Windows 95 answered, the probe's timer ticks and its count of
    # paint and pointer messages, the pictures and the times.
    set(q86err_words)
    if(NOT FOREVER95_WIN95_COMDLG32)
        set(q86err_words
            "|n=105|t0=c:\\w95t\\q86\\nosuch.txt?T" "|n=104|t0=c:\\w95t\\q86\\nosuch.txt?N"
            "|t1=his file cannot be found|t2=.?Make sure that the cor|t3=rect path and filename a"
            "|t1=o such file was found.?S|t2=ee that the folder and t|t3=he file name you gave ar"
            "|p=2|t1=re given." "|p=2|t1=e right."
            "|t1=The path does not exist.|t2=?Make sure that the corr|t3=ect path is given."
            "|t1=No folder has this name.|t2=?Check that the folder y|t3=ou named is right."
            "|n=72|t0=C:\\W95T\\Q86\\NEW2.TXT?Thi" "|n=68|t0=C:\\W95T\\Q86\\NEW2.TXT?No "
            "|t1=s file does not exist.?D|t2=o you want to create it?"
            "|t1=such file exists yet.?Do|t2= you want a new one?"
            "|n=67|t0=C:\\W95T\\Q86\\A.TXT?This f" "|n=63|t0=C:\\W95T\\Q86\\A.TXT?A file"
            "|t1=ile already exists.??Rep|t2=lace existing file?"
            "|t1= has this name.??Save it|t2= over that one?")
    else()
        set(q86err_words
            "|dlg|f=e3b|t=Open|rc=191,198,457,324|" "|dlg|f=e3b|t=Open|rc=189,198,455,324|"
            "|dlgc|f=e3b|cl=0,0,260,101|off=167,155|" "|dlgc|f=e3b|cl=0,0,260,101|off=165,155|"
            "|ctl|f=e3b|d=0|i=0|c=Button|id=2|st=0x50030001|rc=92,67,167,90"
            "|ctl|f=e3b|d=0|i=0|c=Button|id=2|st=0x50030001|rc=93,67,168,90"
            "|shotw|f=CD22|c=#32770|r=191,198,457,324|" "|shotw|f=CD22|c=#32770|r=189,198,455,324|")
    endif()
    list(APPEND q86err_words
        "|dlg|f=e4b|t=Open|rc=221,198,427,324|" "|dlg|f=e4b|t=Open|rc=219,198,425,324|"
        "|dlgc|f=e4b|cl=0,0,200,101|off=197,155|" "|dlgc|f=e4b|cl=0,0,200,101|off=195,155|"
        "|shotw|f=CD23|c=#32770|r=221,198,427,324|" "|shotw|f=CD23|c=#32770|r=219,198,425,324|")
    forever95_add_w95t_test(Q86ERR
        "eddebcff466b86ab9fe7ad9af9ab9dbcacd38928c5702bc3ec89ffb2d0a75a87"
        DISK w95t_shell
        SKIP "\\|env2?\\|" "\\|docs\\|f=e[0-9A-Za-z]+\\|"
        REPLACE "Q86ERR|recent|n=1|over=0" "Q86ERR|recent|n=0|over=0"
                "|docs|f=start|had=1|n=2|over=0" "|docs|f=start|had=0|n=0|over=0"
                "|regw|when=before|xs=13|xv=2|ss=6|rv=2" "|regw|when=before|xs=-1|xv=-1|ss=-1|rv=-1"
                "|regw|when=after|xs=13|xv=2|ss=6|rv=2" "|regw|when=after|xs=0|xv=0|ss=-1|rv=-1"
                ${q86err_words}
        MASK "(\\|(hk|hki|hkn|hkx|hky|hkr|hkf|fr|own)\\|c=[a-z0-9]+\\|i=)[0-9]+" "\\1*"
             "(\\|m=NCACTIVATE\\|w=[01]\\|l=)[0-9]+" "\\1*"
             "(\\|m=WINDOWPOSCHANGING\\|pos=0,0\\|size=0,[0-9]+\\|fl=)0x0000000[04]" "\\1*"
             "(\\|name\\|f=[a-z0-9]+\\|r=)[0-9]+" "\\1*"
             "(\\|hkr\\|c=[a-z0-9]+\\|i=\\*\\|m=FILEOK\\|w=0x00000000\\|l=)0x[0-9A-F]+" "\\1*"
             "(\\|k?ret\\|f=[a-zA-Z0-9]+\\|.*\\|ht=)[0-9]+(\\|gd=[0-9]+\\|nz=)[0-9]+" "\\1*\\2*"
             "(\\|shot\\|f=CD[0-9A-Z]+\\|)file=[01]\\|crc=0x[0-9A-F]+" "\\1*"
             "(\\|shotw\\|f=CD[0-9A-Z]+\\|c=[^|]+\\|r=[0-9,]+\\|crc=)0x[0-9A-F]+" "\\1*"
             "(\\|time\\|p=[a-zA-Z0-9]+\\|ms=)[0-9]+" "\\1*"
        TIMEOUT 60
        LABELS win32)

    # FindTextA and ReplaceTextA (Q86FIND, Q86CDLG.EXE /find): the boxes with
    # a hook, their flags and controls, what they send their owner, and the
    # structures they refuse; and GetFileTitleA for a 4.0 program, the names
    # the shell shows. Replaced: the reference machine's Recent folder and
    # Explorer keys, which a fresh disk and registry lack. Left out: a
    # DM_GETDEFID Windows 95 sends the box inside FindTextA once it is shown,
    # from a part the hook does not trace (PROVISIONAL), with the program's
    # own readout of it. Masked: the hook's count of the messages, which the
    # left-out ones shift; the handle WM_NCACTIVATE names; the pictures and
    # the times.
    forever95_add_w95t_test(Q86FIND
        "eddebcff466b86ab9fe7ad9af9ab9dbcacd38928c5702bc3ec89ffb2d0a75a87"
        DISK w95t
        SKIP "\\|env2?\\|" "\\|hk\\|c=[a-z0-9]+\\|i=[0-9]+\\|m=0x00000400\\|"
        REPLACE "Q86FIND|recent|n=1|over=0" "Q86FIND|recent|n=0|over=0"
                "|docs|f=start|had=1|n=2|over=0" "|docs|f=start|had=0|n=0|over=0"
                "|regw|when=before|xs=13|xv=2|ss=6|rv=2" "|regw|when=before|xs=-1|xv=-1|ss=-1|rv=-1"
                "|regw|when=after|xs=13|xv=2|ss=6|rv=2" "|regw|when=after|xs=-1|xv=-1|ss=-1|rv=-1"
        MASK "(\\|(hk|hki|hkn|hkx|hky|fr|own)\\|c=[a-z0-9]+\\|i=)[0-9]+" "\\1*"
             "(\\|m=NCACTIVATE\\|w=[01]\\|l=)[0-9]+" "\\1*"
             "(\\|shot\\|f=CD[0-9]+\\|)file=[01]\\|crc=0x[0-9A-F]+" "\\1*"
             "(\\|shotw\\|f=CD[0-9]+\\|c=[^|]+\\|r=[0-9,]+\\|crc=)0x[0-9A-F]+" "\\1*"
             "(\\|time\\|p=[a-z0-9]+\\|ms=)[0-9]+" "\\1*"
        TIMEOUT 60
        LABELS win32)

    # PrintDlgA and PageSetupDlgA with no printer (Q99BARE2), each in a child,
    # under the shell, as copy B ran under Explorer: FALSE and
    # PDERR_NODEFAULTPRN, and the box unless PD_NOWARNING or PSD_NOWARNING.
    # Replaced: the box's words, ours where Windows 95's are, but in a build
    # that carries its own (FOREVER95_WIN95_COMDLG32). Masked: the pictures;
    # how many ticks of the probe's timer the box was up for, and the times.
    set(q99bare2_words)
    if(NOT FOREVER95_WIN95_COMDLG32)
        set(q99bare2_words
            "|n=163|t0=There is no default prin" "|n=148|t0=No printer is the defaul"
            "|t1=ter.?To install and sele|t2=ct a default printer, cl|t3=ick the Start button, po"
            "|t1=t.?To add one, open the |t2=Start menu, then Setting|t3=s, click Printers, and t"
            "|t1=int to Settings, click P|t2=rinters, and then double|t3=-click Add Printer."
            "|t1=hen double-click Add Pri|t2=nter. Then follow its st|t3=eps.")
    endif()
    forever95_add_w95t_test(Q99BARE2
        "3a3b3bc03a946eeb80c15cb5141f98fbdca8915f2f0a248835177f8c63900c41"
        SHELL
        DISK w95t_shell
        SKIP "\\|env2?\\|"
        REPLACE ${q99bare2_words}
        MASK "(\\|shot\\|f=Q99P[16]\\|)file=[01]\\|crc=0x[0-9A-F]+" "\\1*"
             "(\\|shotw\\|f=Q99P[16]\\|c=[^|]+\\|r=[0-9,]+\\|crc=)0x[0-9A-F]+" "\\1*"
             "(\\|kret\\|f=[a-z0-9]+\\|.*\\|pt=)[0-9]+" "\\1*"
             "(\\|time\\|p=[a-z0-9]+\\|ms=)[0-9]+" "\\1*"
        TIMEOUT 60
        LABELS gui)

    # WinRAR 2.00's installer (Q94RAR, Q94RAR.EXE alone), RARLAB's own, kept in
    # local/ and given beside the probe: its four pages, the files it puts in
    # C:\WinRAR and the classes it writes. It nests its calls eleven deep. Left
    # as the reference machine had them: its .zip key, Internet Explorer's, with
    # no default value. Replaced: the welcome page's Next, the default button
    # there because the page was activated and its first button took the focus,
    # where this kernel leaves a program's first window inactive under its
    # starter's (T11). Masked: the pictures, and the install folder's edit, whose
    # text another process reads as the edit's own here (ADR-097).
    forever95_add_w95t_test(Q94RAR
        "07169f7e21c377c55f1a35e599e841e39d177dd634f60d60d1663bf65b936fb9"
        DISK w95t
        LOCAL_LIBRARIES "apps/archivers/dl/winrar200.exe"
                        "aa265efd40fe8ebfa74aa9fa216d1de759acb959948ceb25326f5ab33f3ccc99"
        SKIP "\\|env2?\\|" "\\|clsv\\|c=before\\|k=\\.zip\\|"
        REPLACE "Q94RAR|pre|mask=0x00000004" "Q94RAR|pre|mask=0x00000000"
                "Q94RAR|cls|c=before|k=.zip|st=0" "Q94RAR|cls|c=before|k=.zip|st=2"
                "Q94RAR|ctl|id=102|cl=Button|r=116,221,191,244|st=0x50010001"
                "Q94RAR|ctl|id=102|cl=Button|r=116,221,191,244|st=0x50010000"
        MASK "(\\|shot\\|f=I0[1-4]\\|)file=[01]\\|crc=0x[0-9A-F]+" "\\1*"
             "(\\|ctl\\|id=104\\|vis=1\\|en=1\\|t=).*$" "\\1text"
             "(\\|shotw\\|f=I0[1-4]\\|c=#32770\\|r=[0-9,]+\\|crc=)0x[0-9A-F]+" "\\1*"
        TIMEOUT 120
        LABELS winrar)

    # UnRAR.exe, WinRAR 2.00's console extractor (Q94UNRAR, Q94RAR.EXE /unrar),
    # installed first, run detached with a file as its standard handles: its
    # output and the files it extracts.
    # Left out: the install this test makes first, where the reference had
    # installed already. Masked: the time the folder it extracts was made.
    forever95_add_w95t_test(Q94UNRAR
        "07169f7e21c377c55f1a35e599e841e39d177dd634f60d60d1663bf65b936fb9"
        DISK w95t
        LOCAL_LIBRARIES "apps/archivers/dl/winrar200.exe"
                        "aa265efd40fe8ebfa74aa9fa216d1de759acb959948ceb25326f5ab33f3ccc99"
        SKIP "\\|env2?\\|" "\\|ensure\\|installed=1$"
        MASK "(\\|filex\\|c=uout\\|n=Example\\|a=0x00000010\\|t=).*$" "\\1now"
        TIMEOUT 120
        LABELS winrar)

    # WinRAR.exe itself (Q94XTRC, Q94RAR.EXE /extract), installed first, opening
    # the archive it comes with: its window, Test, Extract, which extracts
    # beside the archive, and Extract..., whose old-style Open box (COMDLG32's
    # in ring 3, ADR-209) the probe walks down to C:\W95T\TMP\Q94X, reading the
    # folder list from its own process, and which extracts there; then its
    # Select drive box. D: stands for the reference machine's empty CD-ROM.
    # Left out: the install this test makes first; the authenticity child,
    # which Windows 95 kept above the list and this kernel below the buttons,
    # with its statics placed by Windows 95's frame for a program written for
    # Windows 3.1, not drawn here; the N&etwork... button Windows 95 adds to the
    # box on the reference machine, which has a network. Replaced: the WS_BORDER
    # Windows 95 leaves on the boxes' lists for that program, whose dialogs it
    # draws flat, as Windows 3.1 did, where this kernel draws them in 3D with a
    # sunken edge. Masked: where its window goes, Windows 95's default cascade
    # (T11); its list's size, by the same frame; the two boxes' sizes and
    # places, from the bold font Windows 95 gives that program's dialogs, and
    # their DS_3DLOOK; the edits' texts, which another process reads as the
    # edits' own here (ADR-097); how many folders the test's C: and C:\W95T hold;
    # the time Example was made; the pictures.
    forever95_add_w95t_test(Q94XTRC
        "07169f7e21c377c55f1a35e599e841e39d177dd634f60d60d1663bf65b936fb9"
        DISK w95t
        SLAVE_DRIVE flop
        LOCAL_LIBRARIES "apps/archivers/dl/winrar200.exe"
                        "aa265efd40fe8ebfa74aa9fa216d1de759acb959948ceb25326f5ab33f3ccc99"
        SKIP "\\|env2?\\|" "\\|ensure\\|installed=1$" "\\|ctl2?\\|id=(0|-1)\\|"
             "\\|ctl\\|id=1037\\|"
        REPLACE "|cl=ListBox|r=16,57,177,155|st=0x50A11053" "|cl=ListBox|r=16,57,177,155|st=0x50211053"
                "|cl=ListBox|r=205,302,363,408|st=0x50A01053" "|cl=ListBox|r=205,302,363,408|st=0x50201053"
                "|cl=ListBox|r=127,35,179,50|st=0x50810203" "|cl=ListBox|r=127,35,179,50|st=0x50010203"
        MASK "(\\|win\\|c=W01\\|cl=RarWindow\\|r=)[0-9,]+" "\\1place"
             "(\\|shot\\|f=W0[135]\\|)file=[01]\\|crc=0x[0-9A-F]+" "\\1*"
             "(\\|shotw\\|f=W0[135]\\|c=[^|]+\\|r=)[0-9,]+\\|crc=0x[0-9A-F]+" "\\1*"
             "(\\|ctl\\|id=301\\|cl=ListBox\\|r=)[0-9,]+" "\\1size"
             "(\\|win\\|c=W0[35]\\|cl=#32770\\|r=)[0-9,]+\\|st=0x94C800C[04]" "\\1place"
             "(\\|ctl\\|id=(1|2|1038|1041|1088|1089|1090|1091|1120|1121|1136|1137|1039|1152)\\|cl=[A-Za-z]+\\|r=)[-0-9,]+"
             "\\1size"
             "(\\|ctl\\|id=10[12]\\|cl=(ListBox|Static)\\|r=)[-0-9,]+" "\\1size"
             "(\\|ctl\\|id=(1039|1152)\\|vis=1\\|en=1\\|t=).*$" "\\1text"
             "(\\|navto\\|stc1=[^|]*\\|own=).*$" "\\1text"
             "(\\|nav\\|step=[12]\\|)n=[0-9]+\\|at=[0-9]+" "\\1*"
             "(\\|filex\\|c=xout\\|n=Example\\|a=0x00000010\\|t=).*$" "\\1now"
        TIMEOUT 120
        LABELS winrar)

    # A list box's other modes (Q38LBOX): several selected items, columns, a
    # horizontal extent, and a sorted box that asks its parent about keys
    # (ADR-151). Replaced, as the reference machine's: its console (after=)
    # and ACTIVATEAPP's thread, and the stack address of LB_GETSELITEMS's
    # buffer. Left out, on the box with LBS_NOINTEGRALHEIGHT: where Windows 95
    # paints when LB_SETHORIZONTALEXTENT brings a horizontal bar (it erases the
    # parent inside SetWindowPos and leaves the box's own frame to its next
    # paint, where this kernel draws the frame at once and erases the parent
    # after), and the repaints LB_SETCURSEL and LB_DELETESTRING make at once
    # after LB_SETITEMHEIGHT, which nothing here explains yet. In the committed
    # tree, whose System font is Wine's copy, the pixel rows its glyphs cross
    # are left out too; a local build with Windows 95's fonts holds them.
    set(q38lbox_skip
        "\\|env2?\\|"
        "\\|n_geom\\|[0-9]+\\|[SGDR]\\|(NCPAINT|ERASEBKGND|PAINT|CTLCOLORLISTBOX)\\|"
        "\\|n_misc\\|[0-9]+\\|[SGDR]\\|(ERASEBKGND|PAINT|CTLCOLORLISTBOX)\\|")
    if(NOT FOREVER95_WIN95_FONTS)
        list(APPEND q38lbox_skip
            "\\|px\\|f=a_px\\|y=(8|9|24|25|40|41)\\|"
            "\\|px\\|f=e_px\\|y=(7|8|9|19|2[0-6]|40|41)\\|")
    endif()
    forever95_add_w95t_test(Q38LBOX
        "55aba64601788088aa6506b6b110fc0b404fd54586aa238ccfcf31cebfc47777"
        UNINDEX
        REPLACE "|after=other|" "|after=null|" "|l=tid" "|l=0"
                "|l=0x0063FC40" "|l=0x0055FF18"
        SKIP ${q38lbox_skip}
        TIMEOUT 120
        ALSO_CPU 486)

    # Owner draw and the static kinds (Q39ODRAW): owner-drawn list boxes, fixed
    # and variable, sorted by WM_COMPAREITEM; an owner-drawn combo box; an
    # owner-drawn button and static; owner-drawn menu items in a popup and in
    # the bar; and every kind of static (ADR-152, ADR-153, ADR-154).
    # Replaced, as the reference machine's: its console (after=), ACTIVATEAPP's
    # thread, and the popup menu's handle. Masked on both sides: what Windows 95
    # left in the structures as its stack had it, which changed from run to run
    # (a fixed box's and the combo box's rows' WM_MEASUREITEM item and value,
    # the width the combo box's field and every variable row was first asked
    # with, each menu's first itemWidth, and an owner-drawn button's and
    # static's item). Left out: the paint the window owes after a list box
    # gets its scroll bar while being filled, which Windows 95 left this
    # overlapped window and no dialog (Q28DLG), for no reason found yet; and in
    # the committed tree, whose System font is Wine's copy, the text statics'
    # ink, which a local build with Windows 95's fonts holds.
    set(q39odraw_skip
        "\\|env2?\\|"
        "\\|(lf_fill|lv_fill)\\|[0-9]+\\|([GD]\\|PAINT\\|m\\||R\\|PAINT\\|)")
    if(NOT FOREVER95_WIN95_FONTS)
        list(APPEND q39odraw_skip "\\|ink\\|f=(simple|nowrap|sunken)\\|")
    endif()
    forever95_add_w95t_test(Q39ODRAW
        "799f51f8b09d3b81528ec77962752923bc6fcdd8605b26c12ec92d4ae0160f66"
        UNINDEX
        REPLACE "|after=other|" "|after=null|" "|l=tid" "|l=0"
                "w=0x00000278|l=0x00000000" "w=0x00002001|l=0x00000000"
                "|l=0x00000278" "|l=0x00002001"
        MASK "(\\|mi2?\\|t=[23]\\|id=[13]\\|)item=[0-9]+(\\|w=[0-9]+\\|h=[0-9]+\\|)data=0x[0-9A-F]+"
             "\\1item=*\\2data=*"
             "(\\|mi2?\\|t=3\\|id=3\\|item=-1\\|)w=[0-9]+" "\\1w=*"
             "(\\|mi2?\\|t=2\\|id=2\\|item=[0-9]+\\|)w=[0-9]+" "\\1w=*"
             "(\\|mi\\|t=1\\|id=0\\|item=(300|401)\\|)w=[0-9]+" "\\1w=*"
             "(\\|di\\|t=[45]\\|id=[56]\\|)item=-?[0-9]+" "\\1item=*"
        SKIP ${q39odraw_skip}
        TIMEOUT 120
        ALSO_CPU 486)

    # Fonts (Q35FONT): the faces and their sizes, the stock fonts, the
    # mapper's choices, widths, synthesized bold, italic, underline and
    # strike-out, alignment and ExtTextOutA (ADR-144, ADR-145). There is no
    # TrueType here, so what Windows 95 answered with a TrueType face is left
    # out: the matrix's Arial, Times New Roman and Courier New, a face nobody
    # has where it chose Arial, and those families. The probe's Arial block
    # comes out as the face the mapper chose instead, so its lines go on both
    # sides; they carry no face, so they are told apart by their boxes. The
    # dialog in Arial 8 is left out with the other TrueType faces.
    set(q35font_skip
        "\\|env2?\\|"
        "\\|(tm|ext)\\|f=(7|8|9),"
        "\\|(bold|italic|uline|strike|extent)\\|f=arial\\|"
        "\\|(dlg|dlgfont)\\|f=Q35D5\\|")
    if(FOREVER95_WIN95_FONTS)
        # A local assets build has Windows 95's own raster faces: every line
        # of theirs is held, but the Arial block is MS Sans Serif 8's, the face
        # standing in for Arial until TrueType, so that one's inked lines go
        # with it.
        list(APPEND q35font_skip
            "\\|(tm|ext)\\|f=(10|11),((0|8|10|13|20|24|-11|-16),700|-21,[47]00)\\|"
            "\\|fam\\|face=(Modern|Marlett|Arial|Courier New|Times New Roman|Wingdings)\\|"
            "\\|fam\\|face=Symbol\\|type=4\\|" "\\|fsize\\|face=Symbol\\|th=39\\|"
            "\\|ink\\|f=([rbx]_HI|r_lI)\\|box=2,5," "\\|ink\\|f=[rus]_Hg\\|box=2,5,1[45],15\\|"
            "\\|ink\\|f=i_lI\\|box=3,5,9,13\\|" "\\|bold\\|f=heavy\\|n=(57|68|73)\\|"
            "\\|ink\\|f=r_HI\\|box=3,4,12,13\\|" "\\|ink\\|f=[bx]_HI\\|box=3,4,14,13\\|"
            "\\|ink\\|f=r_lI\\|box=3,4,6,13\\|" "\\|ink\\|f=i_lI\\|box=4,4,11,13\\|"
            "\\|ink\\|f=r_Hg\\|box=3,4,16,15\\|" "\\|ink\\|f=[us]_Hg\\|box=2,4,16,15\\|")
    else()
        # The committed faces are Wine's copies of Windows 95's System,
        # Fixedsys, MS Sans Serif 13, 16 and 20, Courier 13 and Small Fonts
        # 11, with Spleen as Terminal. What Windows 95 answered from a strike
        # or a face they lack is left out too: the faces' sizes and families,
        # the requests it answered with one (Terminal, Small Fonts but 11, MS
        # Serif, MS Sans Serif 24, Courier 16 and 20), and the two stock fonts
        # drawn in one (OEM_FIXED_FONT, DEVICE_DEFAULT_FONT). The Arial block
        # comes out as MS Sans Serif 8's here, so that one's lines go with it.
        # Wine's g differs from Windows 95's, so the inked "Hg" and the
        # underlines crossing it go, and its Small Fonts 1 is narrower.
        list(APPEND q35font_skip
            "\\|(tm|ext)\\|f=(2|4|6),"
            "\\|(tm|ext)\\|f=3,(24|-21),"
            "\\|(tm|ext)\\|f=5,(0|16|20|24|-16|-21),"
            "\\|(tm|ext)\\|f=(10|11),(0|8|10|13|24|-11|-16|-21),"
            "\\|(tm|ext)\\|f=(10|11),(16,400|-13,400|20,700)\\|"
            "\\|(ext|stocktm)\\|f=(oemfix|devdef)\\|"
            "\\|fsize\\|face=(Terminal|MS Serif|Symbol)\\|"
            "\\|fsize\\|face=MS Sans Serif\\|th=(24|29|37)\\|"
            "\\|fsize\\|face=Courier\\|th=(16|20)\\|"
            "\\|fsize\\|face=Small Fonts\\|th=([3568]|10)\\|"
            "\\|fam\\|face=(MS Serif|Symbol|Small Fonts|Modern|Marlett|Arial|Courier New|Times New Roman|Wingdings)\\|"
            "\\|famend\\|"
            "\\|ink\\|f=[rbx]_HI\\|box=(2,5,|3,4,1[24],13\\|)"
            "\\|ink\\|f=[ri]_lI\\|box=(2,5,|3,5,9,13\\||3,4,6,13\\||4,4,11,13\\|)"
            "\\|bold\\|f=heavy\\|n=(57|73)\\|"
            "\\|ink\\|f=[rus]_Hg\\|" "\\|uline\\|f=(mss8|mss10)\\|"
            "\\|widths\\|f=small\\|ok=1\\|from=32\\|")
    endif()
    forever95_add_w95t_test(Q35FONT
        "adc40768ffd5083257a00f86ac7fb1c08e75647c25de8432b7c3320f8c077e88"
        SKIP ${q35font_skip}
        TIMEOUT 120
        ALSO_CPU 486)

    # MessageBoxA (Q21MBOX). Every box's place, size and controls are Windows
    # 95's, and so are its pixels but for its caption, which this kernel draws
    # in another face; in the committed tree the buttons' labels are Wine's
    # glyphs too. Handles are Windows 95's own there; each box makes as many
    # windows as Windows 95's, its icon a static of its own, so ours stay 10
    # below from the first box on. Also left out: the pointer, which Windows 95
    # told the owner of again, by a move, once a box closed by a key had gone
    # (settle), and the HTERROR cursor questions it asked a disabled owner from
    # a record still pending after a click (mb_calc), so the indices with them.
    set(q21mbox_skip "\\|settle\\|[0-9]+\\|[SGDR]\\|(NCHITTEST|SETCURSOR|NCMOUSEMOVE|MOUSEMOVE)\\|"
        "\\|mb_[a-z_]+\\|[0-9]+\\|S\\|SETCURSOR\\|a\\|w=a\\|hit=-2\\|msg=MOUSEMOVE"
        "\\|mb_[a-z_]+\\|[0-9]+\\|R\\|SETCURSOR\\|")
    if(NOT FOREVER95_WIN95_FONTS)
        list(APPEND q21mbox_skip "\\|px\\|f=box_bottom\\|")
    endif()
    forever95_add_w95t_test(Q21MBOX
        "91d8e52810a9866c3c688edc529736cdfcc30cc8a6b8dda10a323e518e942061"
        UNINDEX
        REPLACE "after=other|pos=0,0|size=0,0|flags=0x00000043"
                "after=null|pos=0,0|size=0,0|flags=0x00000043"
                "after=other|pos=40,40|size=360,240|flags=0x00001847"
                "after=null|pos=40,40|size=360,240|flags=0x00001847" "|l=tid" "|l=0"
                "l=0x00000290" "l=0x00000286" "l=0x0000029C" "l=0x00000292"
                "l=0x000002B0" "l=0x000002A6" "l=0x000002C0" "l=0x000002B6"
                "l=0x000002D4" "l=0x000002CA" "l=0x000002E0" "l=0x000002D6"
                "l=0x000002EC" "l=0x000002E2"
        SKIP ${q21mbox_skip}
        TIMEOUT 30
        ALSO_CPU 486)

    # Q23SCROL: a window's own scroll bars, their calls, their pixels, their
    # hit tests, and presses on them held, dragged and double-clicked, held in
    # order to what Windows 95 did (ADR-114, ADR-115). The reference had
    # TSTRUN's console in the foreground. Left out:
    # - the tick lines, which time the repeats in Windows 95's 55 ms steps
    #   where this kernel counts 10 ms ones;
    # - nTrackPos right after EnableScrollBar disabled both arrows, which
    #   Windows 95 answered as 0, unexplained (PROVISIONAL);
    # - the WM_PAINT after both bars were hidden and shown again: the update
    #   region here is a bounding box, which the gained L-shape fills;
    # - the WM_PAINT after the restore: a window that moves and changes size
    #   is painted again whole here, where Windows 95 kept the pixels of a
    #   class without CS_HREDRAW or CS_VREDRAW (PROVISIONAL).
    # For the same reason, Windows 95 told its maximized and restored frame
    # by region where this kernel tells the whole frame, as Windows 95 did for
    # Q15NCWIN's window, whose class redraws.
    forever95_add_w95t_test(Q23SCROL
        "5bab95c455563acdc59fb09b767737895bdc2796fd3ac64be2b04b56f2246d4f"
        UNINDEX
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
                "dbl_caption|S|NCPAINT|p|rgn=set" "dbl_caption|S|NCPAINT|p|w=1"
                "restore_window|S|NCPAINT|p|rgn=set" "restore_window|S|NCPAINT|p|w=1"
        SKIP "\\|tick\\|" "\\|info\\|at=disable_both\\|"
             "\\|(show_both|restore_window)\\|[0-9]+\\|[GDR]\\|PAINT\\|"
        TIMEOUT 120
        ALSO_CPU 486)

    # Q22MEMO: Notepad's text box, a multi-line EDIT, held in order to what
    # Windows 95 did with it: typing, keys, the mouse, the clipboard, undo,
    # wrapping, its own scroll bars, the limit and its handle (ADR-112,
    # ADR-117), in its font, SYSTEM_FIXED_FONT, as on Windows 95. The
    # reference had TSTRUN's console in the foreground. Left out as
    # unexplained (PROVISIONAL):
    # - a pointer move Windows 95 made up over the box's bar after a redraw
    #   (redraw_on, bar_pixels);
    # - how often a box just created asks for its colours before its first
    #   paint (bar_pixels);
    # - where a replacement scrolls the box sideways, Windows 95 asks for its
    #   colours a third time before it tells EN_HSCROLL, this box after
    #   (handle).
    # The pixel rows are left out in the committed tree, whose Fixedsys is
    # Wine's copy, not every letter of which is Windows 95's; with Windows 95's
    # own fonts (a local assets build) they are held but for the corner between
    # the box's bars, where Windows 95 draws a size grip for a box in its
    # sizable parent's corner and this window system does not. The handle's raw
    # value belongs to the boot that made it.
    set(q22memo_skip
        "\\|0118\\|" "\\|raw\\|"
        "\\|(redraw_on|bar_pixels)\\|[0-9]+\\|([SR]\\|SETCURSOR|G\\|NCMOUSEMOVE)\\|"
        "\\|bar_pixels\\|[0-9]+\\|[SRGD]\\|(CTLCOLOREDIT|PAINT)\\|"
        "\\|handle\\|[0-9]+\\|[SRGD]\\|(CTLCOLOREDIT|PAINT|COMMAND)\\|")
    if(FOREVER95_WIN95_FONTS)
        list(APPEND q22memo_skip
             "\\|px\\|w=empty_b\\|y=1(59|6[0-9]|70)\\|part=1[01]\\|"
             "\\|px\\|w=vbar\\|y=1(59|6[0-9]|70)\\|part=0\\|"
             "\\|px\\|w=hbar\\|y=1(59|6[0-9]|70)\\|part=[45]\\|")
    else()
        list(APPEND q22memo_skip "\\|pxq?\\|")
    endif()
    forever95_add_w95t_test(Q22MEMO
        "b973a81677ee27ea400e8ab584cbffc506964c26a4b3aeea4cace44dd5bd990b"
        UNINDEX
        REPLACE "after=other" "after=null" "|l=tid" "|l=0"
        SKIP ${q22memo_skip}
        TIMEOUT 120
        ALSO_CPU 486)

    # Q24FIND: the Find box Notepad opens, held in order to what Windows 95
    # did with it (ADR-122): FindTextA's box and its controls, typing, Enter,
    # Alt+C, a click on Find Next, Alt+U, a click on the owner, SetFocus on
    # the box, Escape, and a second box closed with Cancel. The reference
    # had TSTRUN's console in the foreground, and the keys it injected carry
    # a reserved bit this kernel's do not; the box's HWNDs and the
    # registered message's number belong to the boot that made them. The
    # caret's WM_SYSTIMER is not modelled, so it and the line
    # IsDialogMessageA prints after each message are left out.
    forever95_add_w95t_test(Q24FIND
        "664d386c6d88923a7d5aea7fbd46511beb31fec8ebe85db7a20f4084ee027779"
        UNINDEX
        REPLACE "after=other|pos=0,0|size=0,0|flags=0x00000043"
                "after=null|pos=0,0|size=0,0|flags=0x00000043"
                "after=other|pos=40,40" "after=null|pos=40,40"
                "|l=tid" "|l=0" "|up=0|rsv=4" "|up=0" "|up=1|rsv=4" "|up=1"
                "|l=0x00000314" "|l=0x00000286" "|l=0x00000340" "|l=0x000002B2"
        SKIP "\\|0118\\|" "\\|idm\\|" "\\|raw\\|"
        ALSO_CPU 486)

    # Q25NLS: the locale, date and time formats, the word sort, wsprintfA,
    # RegisterWindowMessageA and GetFileTitleA Notepad's startup and Time/Date
    # use, held line for line to what Windows 95 answered. This kernel has
    # one locale, so the two German lines are left out (ADR-109); the raw
    # numbers belong to the boot that made them.
    forever95_add_w95t_test(Q25NLS
        "0ae96e4b703480d7fd2f16b70612e15aca00bd89f87db041739a734f8919d371"
        SKIP "\\|loc\\|n=de_" "\\|raw\\|"
        ALSO_CPU 486)

    # The G programs draw with pens and brushes and say only that their calls
    # returned; what they drew is each held to its own frame (ADR-092), drawn
    # into a memfb and on the 486. G01LINE's cross and G05PEN's wide line are
    # Windows 95's pixels, measured by Q14GDI; the others are built from the
    # rules Q14GDI measured.
    set(gdi_programs
        G01LINE "6f17b4d665d85f9da2c2c37a28184a586e7e826c59c9ad989987bb58fc535f1a"
        G02RECT "34d7b7aa5109d5b27380457f7216e5a3cc677fd9cabec9392cff66e7c00557e6"
        G03ELPS "76dd6e164df7d2ae893bbf1814761fba239261b735e33e9127d3d3b2a5849021"
        G04TEXT "101398c8451d7236f1e73e7061d50c14f318b69f6f20f0167ba58265772018df"
        G05PEN "f0dded8a1685d02fc3a864826903ff2af11cd3f02ccdf1e5cb62cc09e7e36199"
        G06BRSH "267f383db15a80536f1136a78dea5e37129e8727f14ae73a81e674d1c9029d88"
        G08TCOL "5ed87fb3e72b54ad2a9e269370cd7c0979a66f2ecb99a7941b8c9d03afc1cafa"
        G15OBJ "4dda6a37c34fb5f9ad1802ac4106ff2308127b5af5ab257c1461acc3d9643f4a")
    list(LENGTH gdi_programs gdi_length)
    math(EXPR gdi_last "${gdi_length} - 1")
    foreach(gdi_index RANGE 0 ${gdi_last} 2)
        list(GET gdi_programs ${gdi_index} gdi_id)
        math(EXPR gdi_hash_index "${gdi_index} + 1")
        list(GET gdi_programs ${gdi_hash_index} gdi_hash)
        string(TOLOWER "${gdi_id}" gdi_name)

        forever95_add_w95t_test(${gdi_id} "${gdi_hash}")
        forever95_historical_binary(gdi_program "w95tests/REF/OSR2/BIN/${gdi_id}.EXE" "${gdi_hash}")
        forever95_add_qemu_test(
            NAME gui.gdi.${gdi_name}
            SUITE gui.gdi
            DIRECT
            ALSO_CPU 486
            APP "${gdi_program}"
            ARGS "/auto"
            LABELS "gui;gfx;historical"
            EXPECT
                "APP_STDOUT: W95T|${gdi_id}|PASS"
                "APP_EXIT: 0"
                "GUI_FRAME_HASH: scene=gdi fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_GDI_${gdi_id}_SHA256}"
                "CHECK: frame_captured PASS"
                "CHECK: process_exited PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT ${FOREVER95_W95T_REJECT})
    endforeach()

    # Q18RES's dialog from its template, as it first waits for a message: the
    # frame, the menu bar, the radio buttons and check boxes (ADR-104), in a
    # memfb and on the 486, and on the screen GRUB set up.
    forever95_historical_binary(FOREVER95_W95T_Q18RES "w95tests/REF/OSR2/BIN/Q18RES.EXE"
        "e0a2cac28cddff32f931758f31de555e294c6f03f8018649e9d6322673d4f446")
    forever95_add_qemu_test(
        NAME gui.dialog
        DIRECT
        ALSO_CPU 486
        APP "${FOREVER95_W95T_Q18RES}"
        LABELS "gui;gfx;historical"
        EXPECT
            "APP_STDOUT: W95T|Q18RES|PASS"
            "APP_EXIT: 0"
            "GUI_FRAME_HASH: scene=dialog fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_DIALOG_SHA256}"
            "CHECK: frame_captured PASS"
            "CHECK: process_exited PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.dialog_screendump
        APP "${FOREVER95_W95T_Q18RES}"
        SCREENDUMP "${FOREVER95_SCENE_DIALOG_SHA256}"
        LABELS "gui;gfx;historical"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_FRAME_READY: scene=dialog"
            "APP_STDOUT: W95T|Q18RES|PASS"
            "APP_EXIT: 0"
            "GUI_FRAME_HASH: scene=dialog fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_DIALOG_SHA256}"
            "CHECK: frame_captured PASS"
            "TEST_RESULT: PASS"
        REJECT ${FOREVER95_W95T_REJECT})

    # Q32SBAR's window as it first waits for a message: bars across and down,
    # a size grip and a size box (ADR-136), in a memfb and on the 486, and on
    # the screen GRUB set up.
    forever95_historical_binary(FOREVER95_W95T_Q32SBAR "w95tests/REF/OSR2/BIN/Q32SBAR.EXE"
        "e496bd4a60b6065b14e045aa4b4df7a66ab51384fe5a0c77b73487c9e967b000")
    forever95_add_qemu_test(
        NAME gui.scrollbar
        DIRECT
        ALSO_CPU 486
        APP "${FOREVER95_W95T_Q32SBAR}"
        TIMEOUT 120
        LABELS "gui;gfx;historical"
        EXPECT
            "APP_STDOUT: W95T|Q32SBAR|PASS"
            "APP_EXIT: 0"
            "GUI_FRAME_HASH: scene=scrollbar fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_SCROLLBAR_SHA256}"
            "CHECK: frame_captured PASS"
            "CHECK: process_exited PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.scrollbar_screendump
        APP "${FOREVER95_W95T_Q32SBAR}"
        SCREENDUMP "${FOREVER95_SCENE_SCROLLBAR_SHA256}"
        TIMEOUT 120
        LABELS "gui;gfx;historical"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_FRAME_READY: scene=scrollbar"
            "APP_STDOUT: W95T|Q32SBAR|PASS"
            "APP_EXIT: 0"
            "GUI_FRAME_HASH: scene=scrollbar fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_SCROLLBAR_SHA256}"
            "CHECK: frame_captured PASS"
            "TEST_RESULT: PASS"
        REJECT ${FOREVER95_W95T_REJECT})

    # The three kinds of combo box: CBS_SIMPLE's list there, a drop-down's
    # list put down over its window and past it, and a sorted drop-down list
    # with the focus (ADR-137), in a memfb and on the 486, and on the screen
    # GRUB set up.
    forever95_build_pe_fixture(
        NAME app_gui_combo_scene
        SOURCE app_gui_combo_scene.c
        DEF kernel32_gui.def
        LIBRARIES user32_combo_scene.def
        PROFILE minimal
        OUT_VARIABLE gui_combo_scene_fixture)
    forever95_add_qemu_test(
        NAME gui.combo
        DIRECT
        ALSO_CPU 486
        APP "${gui_combo_scene_fixture}"
        LABELS "gui;gfx"
        EXPECT
            "APP_EXIT: 0"
            "GUI_FRAME_HASH: scene=combo fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_COMBO_SHA256}"
            "CHECK: frame_captured PASS"
            "CHECK: process_exited PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT "APP: fault" "PANIC:" "USER_EXCEPTION:")
    forever95_add_qemu_test(
        NAME gui.combo_screendump
        APP "${gui_combo_scene_fixture}"
        SCREENDUMP "${FOREVER95_SCENE_COMBO_SHA256}"
        LABELS "gui;gfx"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_FRAME_READY: scene=combo"
            "APP_EXIT: 0"
            "GUI_FRAME_HASH: scene=combo fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_COMBO_SHA256}"
            "CHECK: frame_captured PASS"
            "TEST_RESULT: PASS"
        REJECT "APP: fault" "PANIC:" "USER_EXCEPTION:")

    # A list box with several items selected, an owner-drawn list box, combo
    # box, button and static, each drawn by the program, and the other kinds
    # of static (ADR-151..153), in a memfb and on the 486, and on the screen
    # GRUB set up.
    forever95_build_pe_fixture(
        NAME app_gui_owner_scene
        SOURCE app_gui_owner_scene.c
        DEF kernel32_gui.def
        LIBRARIES user32_owner_scene.def
        PROFILE minimal
        OUT_VARIABLE gui_owner_scene_fixture)
    forever95_add_qemu_test(
        NAME gui.owner_draw
        DIRECT
        ALSO_CPU 486
        APP "${gui_owner_scene_fixture}"
        LABELS "gui;gfx"
        EXPECT
            "APP_EXIT: 0"
            "GUI_FRAME_HASH: scene=owner_draw fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_OWNER_DRAW_SHA256}"
            "CHECK: frame_captured PASS"
            "CHECK: process_exited PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT "APP: fault" "PANIC:" "USER_EXCEPTION:")
    forever95_add_qemu_test(
        NAME gui.owner_draw_screendump
        APP "${gui_owner_scene_fixture}"
        SCREENDUMP "${FOREVER95_SCENE_OWNER_DRAW_SHA256}"
        LABELS "gui;gfx"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_FRAME_READY: scene=owner_draw"
            "APP_EXIT: 0"
            "GUI_FRAME_HASH: scene=owner_draw fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_OWNER_DRAW_SHA256}"
            "CHECK: frame_captured PASS"
            "TEST_RESULT: PASS"
        REJECT "APP: fault" "PANIC:" "USER_EXCEPTION:")

    # A tool window's small caption, where SHOTSU's shot U06 has one, with
    # AdjustWindowRectEx's answers for Q43USER's nine styles first, in a memfb
    # and on the 486, and on the screen GRUB set up.
    forever95_build_pe_fixture(
        NAME app_gui_tool_scene
        SOURCE app_gui_tool_scene.c
        DEF kernel32_gui.def
        LIBRARIES user32_tool_scene.def
        PROFILE minimal
        OUT_VARIABLE gui_tool_scene_fixture)
    forever95_add_qemu_test(
        NAME gui.tool_window
        DIRECT
        ALSO_CPU 486
        APP "${gui_tool_scene_fixture}"
        LABELS "gui;gfx"
        EXPECT
            "APP_EXIT: 0"
            "GUI_FRAME_HASH: scene=tool_window fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_TOOL_WINDOW_SHA256}"
            "CHECK: frame_captured PASS"
            "CHECK: process_exited PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT "APP: fault" "PANIC:" "USER_EXCEPTION:")
    forever95_add_qemu_test(
        NAME gui.tool_window_screendump
        APP "${gui_tool_scene_fixture}"
        SCREENDUMP "${FOREVER95_SCENE_TOOL_WINDOW_SHA256}"
        LABELS "gui;gfx"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_FRAME_READY: scene=tool_window"
            "APP_EXIT: 0"
            "GUI_FRAME_HASH: scene=tool_window fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_TOOL_WINDOW_SHA256}"
            "CHECK: frame_captured PASS"
            "TEST_RESULT: PASS"
        REJECT "APP: fault" "PANIC:" "USER_EXCEPTION:")

    # ShellAboutA's box, laid out as Windows 95's (ADR-155), in a memfb and on
    # the 486, and on the screen GRUB set up.
    forever95_build_pe_fixture(
        NAME app_gui_about_scene
        SOURCE app_gui_about_scene.c
        DEF kernel32_gui.def
        LIBRARIES user32_about_scene.def shell32_about.def
        PROFILE minimal
        OUT_VARIABLE gui_about_scene_fixture)
    forever95_add_qemu_test(
        NAME gui.about_box
        DIRECT
        ALSO_CPU 486
        APP "${gui_about_scene_fixture}"
        LABELS "gui;gfx"
        EXPECT
            "APP_EXIT: 0"
            "GUI_FRAME_HASH: scene=about_box fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_ABOUT_BOX_SHA256}"
            "CHECK: frame_captured PASS"
            "CHECK: process_exited PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT "APP: fault" "PANIC:" "USER_EXCEPTION:")
    forever95_add_qemu_test(
        NAME gui.about_box_screendump
        APP "${gui_about_scene_fixture}"
        SCREENDUMP "${FOREVER95_SCENE_ABOUT_BOX_SHA256}"
        LABELS "gui;gfx"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_FRAME_READY: scene=about_box"
            "APP_EXIT: 0"
            "GUI_FRAME_HASH: scene=about_box fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_ABOUT_BOX_SHA256}"
            "CHECK: frame_captured PASS"
            "TEST_RESULT: PASS"
        REJECT "APP: fault" "PANIC:" "USER_EXCEPTION:")

    # SHBrowseForFolderA's folder form over a window, the tree drawn as
    # COMCTL32 4.70 draws one (ADR-240): its lines, buttons, pictures and the
    # selected label, on the 486 too, and on the screen GRUB set up.
    forever95_build_pe_fixture(
        NAME app_gui_browse_scene
        SOURCE app_gui_browse_scene.c
        DEF kernel32_gui.def
        LIBRARIES user32_browse_scene.def shell32_browse.def
        PROFILE minimal
        OUT_VARIABLE gui_browse_scene_fixture)
    forever95_add_qemu_test(
        NAME gui.browse_box
        DIRECT
        ALSO_CPU 486
        APP "${gui_browse_scene_fixture}"
        LABELS "gui;gfx"
        EXPECT
            "APP_EXIT: 0"
            "GUI_FRAME_HASH: scene=browse_box fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_BROWSE_BOX_SHA256}"
            "CHECK: frame_captured PASS"
            "CHECK: process_exited PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT "APP: fault" "PANIC:" "USER_EXCEPTION:")
    forever95_add_qemu_test(
        NAME gui.browse_box_screendump
        APP "${gui_browse_scene_fixture}"
        SCREENDUMP "${FOREVER95_SCENE_BROWSE_BOX_SHA256}"
        LABELS "gui;gfx"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_FRAME_READY: scene=browse_box"
            "APP_EXIT: 0"
            "GUI_FRAME_HASH: scene=browse_box fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_BROWSE_BOX_SHA256}"
            "CHECK: frame_captured PASS"
            "TEST_RESULT: PASS"
        REJECT "APP: fault" "PANIC:" "USER_EXCEPTION:")

    # G05PEN's wide line on the screen GRUB set up, where QEMU's own
    # screenshot has to agree with the memfb's hash.
    forever95_historical_binary(FOREVER95_W95T_G05PEN "w95tests/REF/OSR2/BIN/G05PEN.EXE"
        "f0dded8a1685d02fc3a864826903ff2af11cd3f02ccdf1e5cb62cc09e7e36199")
    forever95_add_qemu_test(
        NAME gui.gdi_screendump
        APP "${FOREVER95_W95T_G05PEN}"
        ARGS "/auto"
        SCREENDUMP "${FOREVER95_SCENE_GDI_G05PEN_SHA256}"
        LABELS "gui;gfx;historical"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_FRAME_READY: scene=gdi"
            "APP_STDOUT: W95T|G05PEN|PASS"
            "APP_EXIT: 0"
            "GUI_FRAME_HASH: scene=gdi fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_GDI_G05PEN_SHA256}"
            "CHECK: frame_captured PASS"
            "TEST_RESULT: PASS"
        REJECT ${FOREVER95_W95T_REJECT})

    # SetWindowTextA and GetWindowTextA from inside WM_CREATE.
    forever95_add_w95t_test(U03TITLE
        "13b6d36e88137c850f799f67a9aa7b5836d57e256e40e89cb39e4c6aa8ca16a9")
    # A window's creation refused at WM_NCCREATE and at WM_CREATE: every
    # message it got, held line for line, like the other probes. IsWindow
    # answers TRUE where Windows 95 gave a junk non-zero value (Q07HANDL).
    forever95_add_w95t_test(Q02CFAIL
        "1fb091a98e9306ff6fa5a5a87fd78713e6bb29fb54c5b1991b2de0a48de6c2cd"
        REPLACE "after=other" "after=null" "|l=tid" "|l=0" "is_window=2178901344" "is_window=1"
        SKIP "\\|mouse\\|")
else()
    forever95_add_qemu_test(
        NAME pe.gui_program
        SUITE w95t.run
        APP "${FOREVER95_W95T_U09TIME}"
        ARGS "/auto"
        LABELS "pe;negative"
        EXPECT_FAILURE
        EXPECT
            "PE_ERROR: NOT_CUI"
            "TEST_RESULT: FAIL"
        REJECT
            "APP: entered")
endif()

# Graphics (ADR-068): only a GUI build has any. Scene A is held to the hash
# the host tests are held to, on the guest's own compiler and CPU.
if(FOREVER95_GUI)
    forever95_add_qemu_test(
        NAME gfx.memfb
        ALSO_CPU 486
        APP "${FOREVER95_MODULE_PROBE}"
        LABELS "gfx"
        EXPECT
            "CHECK: memfb_created PASS"
            "CHECK: scene_probes PASS"
            "GUI_FRAME_HASH: scene=primitives fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_PRIMITIVES_SHA256}"
            "CHECK: hash_repeatable PASS"
            "CHECK: hash_pitch_independent PASS"
            "CHECK: padding_untouched PASS"
            "CHECK: memfb_released PASS"
            "TEST_RESULT: PASS")

    # The window device memory is reached through (ADR-069), checked on VGA
    # text memory, which every PC has. QEMU's own loader leaves the display in
    # text mode and the window empty; after GRUB has set a graphics mode the
    # framebuffer holds the bottom of the window and text memory is not there.
    forever95_add_qemu_test(
        NAME mm.device_map
        DIRECT
        APP "${FOREVER95_MODULE_PROBE}"
        LABELS "mm;gfx"
        EXPECT
            "CHECK: kernel_space PASS"
            "CHECK: process_space_first PASS"
            "CHECK: device_mapped PASS"
            "CHECK: device_alias PASS"
            "CHECK: device_shared PASS"
            "CHECK: device_ram_refused PASS"
            "CHECK: device_unmapped PASS"
            "TEST_RESULT: PASS")

    # The framebuffer GRUB sets up from the header's request (ADR-069). The
    # scene hashes as it does in memory, however the loader laid it out.
    forever95_add_qemu_test(
        NAME gfx.lfb
        APP "${FOREVER95_MODULE_PROBE}"
        LABELS "gfx"
        EXPECT
            "GUI: framebuffer addr="
            "GUI: display multiboot-fb 640x480 bpp=32 pitch="
            "CHECK: display_present PASS"
            "CHECK: display_scene_size PASS"
            "CHECK: scene_probes PASS"
            "GUI_FRAME_HASH: scene=primitives fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_PRIMITIVES_SHA256}"
            "TEST_RESULT: PASS")

    # What the emulated display shows, captured by QEMU: its pixels hash to
    # the pinned frame, and to what the guest says it drew (ADR-070).
    forever95_add_qemu_test(
        NAME gfx.screendump
        APP "${FOREVER95_MODULE_PROBE}"
        SCREENDUMP "${FOREVER95_SCENE_PRIMITIVES_SHA256}"
        LABELS "gfx"
        EXPECT
            "GUI: display multiboot-fb 640x480 bpp=32 pitch="
            "CHECK: scene_probes PASS"
            "GUI_FRAME_HASH: scene=primitives fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_PRIMITIVES_SHA256}"
            "GUI_FRAME_READY: scene=primitives"
            "SCREENDUMP: w=640 h=480 sha256=${FOREVER95_SCENE_PRIMITIVES_SHA256}"
            "TEST_RESULT: PASS")

    # The same boot held to a hash it cannot have, which must fail on that
    # alone.
    forever95_add_qemu_test(
        NAME gfx.screendump_rejects
        SUITE gfx.screendump
        APP "${FOREVER95_MODULE_PROBE}"
        SCREENDUMP "0000000000000000000000000000000000000000000000000000000000000000"
        GOLDEN_MISMATCH
        LABELS "gfx;negative"
        EXPECT
            "GUI_FRAME_READY: scene=primitives"
            "TEST_RESULT: PASS")

    # QEMU's own loader ignores the request: no framebuffer, and a boot that
    # goes on without a display.
    forever95_add_qemu_test(
        NAME gfx.no_framebuffer
        DIRECT
        APP "${FOREVER95_MODULE_PROBE}"
        LABELS "gfx"
        EXPECT
            "GUI: display backend multiboot-fb unavailable: no_framebuffer_info"
            "CHECK: display_absent PASS"
            "CHECK: no_framebuffer_info PASS"
            "TEST_RESULT: PASS"
        REJECT
            "GUI: display multiboot-fb")
endif()

# Input (ADR-080, ADR-081): a GUI build brings up the PS/2 controller and
# opens both its lines at boot, on either boot path.
if(FOREVER95_GUI)
    forever95_add_qemu_test(
        NAME input.ps2
        SUITE boot.serial
        APP "${FOREVER95_MODULE_PROBE}"
        LABELS "input;irq"
        ALSO_CPU 486
        EXPECT
            "INPUT: ps2 controller=1 keyboard=1 mouse=1"
            "CHECK: pic PASS"
            "TEST_RESULT: PASS"
        REJECT
            "BOOT_FAILED:"
            "CPU_EXCEPTION:")

    forever95_add_qemu_test(
        NAME input.ps2_direct
        SUITE boot.serial
        DIRECT
        APP "${FOREVER95_MODULE_PROBE}"
        LABELS "input;irq"
        EXPECT
            "INPUT: ps2 controller=1 keyboard=1 mouse=1"
            "CHECK: pic PASS"
            "TEST_RESULT: PASS"
        REJECT
            "BOOT_FAILED:"
            "CPU_EXCEPTION:")

    # Keys and mouse steps injected through QMP come back as generic events,
    # each in order and nothing else: QEMU's keyboard speaks set 2, so this
    # also shows the controller's translation to set 1 is on.
    foreach(device IN ITEMS keyboard mouse)
        forever95_add_qemu_test(
            NAME input.${device}
            SUITE input.events
            APP "${FOREVER95_MODULE_PROBE}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/${device}.script"
            EVENTS_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/${device}.events"
            LABELS "input"
            ALSO_CPU 486
            EXPECT
                "INPUT_READY:"
                "CHECK: input_events PASS"
                "CHECK: input_dropped PASS"
                "CHECK: input_keyboard_in_step PASS"
                "CHECK: input_mouse_in_step PASS"
                "CHECK: input_timestamps PASS"
                "CHECK: input_kernel_ticks PASS"
                "TEST_RESULT: PASS"
            REJECT
                "FAIL"
                "CPU_EXCEPTION:")
    endforeach()
endif()

# The window system (ADR-072 onwards): only a GUI build has one.
if(FOREVER95_GUI AND FOREVER95_CAN_BUILD_PE_FIXTURES)
    # A child destroyed from its parent's WM_DESTROY goes at once, its own
    # child with it, as MFC's frames destroy their control bars; the parent's
    # other children go after, and the parent cannot be destroyed twice.
    forever95_build_pe_fixture(
        NAME app_gui_destroy_family
        SOURCE app_gui_destroy_family.c
        DEF kernel32_gui_destroy_family.def
        LIBRARIES user32_gui_destroy_family.def
        PROFILE minimal
        OUT_VARIABLE gui_destroy_family_fixture)

    forever95_add_qemu_test(
        NAME gui.destroy_family
        APP "${gui_destroy_family_fixture}"
        LABELS "gui;win32"
        ALSO_CPU 486
        EXPECT
            "APP: entered"
            "CHECK: family_destroyed_inside PASS"
            "CHECK: family_order PASS"
            "CHECK: family_gone PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # SetWindowPlacement with a normal rectangle wholly off the work area slides
    # it back, as Paint's first placement at CW_USEDEFAULT's coordinates needs.
    forever95_build_pe_fixture(
        NAME app_gui_placement
        SOURCE app_gui_placement.c
        DEF kernel32_gui_placement.def
        LIBRARIES user32_gui_placement.def
        PROFILE minimal
        OUT_VARIABLE gui_placement_fixture)

    forever95_add_qemu_test(
        NAME gui.placement
        APP "${gui_placement_fixture}"
        LABELS "gui;win32"
        EXPECT
            "APP: entered"
            "CHECK: placement_default PASS"
            "CHECK: placement_far PASS"
            "CHECK: placement_kept PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Compressed DIBs, as Paint's tool strip is one: RLE8 through SetDIBits and
    # RLE4 through StretchDIBits, read back; no DIB section takes either.
    forever95_build_pe_fixture(
        NAME app_gui_dib_rle
        SOURCE app_gui_dib_rle.c
        DEF kernel32_gui_dib_rle.def
        LIBRARIES user32_gui_dib_rle.def gdi32_gui_dib_rle.def
        PROFILE minimal
        OUT_VARIABLE gui_dib_rle_fixture)

    forever95_add_qemu_test(
        NAME gui.dib_rle
        APP "${gui_dib_rle_fixture}"
        LABELS "gui;gfx;win32"
        EXPECT
            "APP: entered"
            "CHECK: rle_set_dibits PASS"
            "CHECK: rle_stretch PASS"
            "CHECK: rle_no_section PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A modal dialog whose owner its caller disabled, as MFC disables its frame
    # around GetSaveFileNameA, hands the activation back to that owner at its
    # end, not to another window of the program.
    forever95_build_pe_fixture(
        NAME app_gui_end_dialog_owner
        SOURCE app_gui_end_dialog_owner.c
        DEF kernel32_gui_end_dialog_owner.def
        LIBRARIES user32_gui_end_dialog_owner.def
        PROFILE minimal
        OUT_VARIABLE gui_end_dialog_owner_fixture)

    forever95_add_qemu_test(
        NAME gui.end_dialog_owner
        APP "${gui_end_dialog_owner_fixture}"
        LABELS "gui;win32"
        EXPECT
            "APP: entered"
            "CHECK: end_owner_ran PASS"
            "CHECK: end_owner_active PASS"
            "CHECK: end_owner_box PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A dialog showing itself inside WM_INITDIALOG and answering TRUE, as the
    # Color box does: no WM_SETFOCUS while nothing had the focus, then its
    # first tab stop takes it (run 12's Q100CFND dm1 and dl1).
    forever95_build_pe_fixture(
        NAME app_gui_dialog_focus
        SOURCE app_gui_dialog_focus.c
        DEF kernel32_gui_dialog_focus.def
        LIBRARIES user32_gui_dialog_focus.def
        PROFILE minimal
        OUT_VARIABLE gui_dialog_focus_fixture)

    forever95_add_qemu_test(
        NAME gui.dialog_focus
        APP "${gui_dialog_focus_fixture}"
        LABELS "gui;win32"
        EXPECT
            "APP: entered"
            "CHECK: gui_dialog_focus_quiet PASS"
            "CHECK: gui_dialog_focus_first PASS"
            "CHECK: gui_dialog_focus_asked PASS"
            "CHECK: gui_dialog_focus_told PASS"
            "CHECK: gui_dialog_focus_modeless PASS"
            "CHECK: gui_dialog_focus_passed PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A child put at the bottom of its siblings by SetWindowPos(HWND_BOTTOM), as
    # MFC puts WordPad's view under the ruler that overlaps it.
    forever95_build_pe_fixture(
        NAME app_gui_child_order
        SOURCE app_gui_child_order.c
        DEF kernel32_gui_child_order.def
        LIBRARIES user32_gui_child_order.def gdi32_gui_child_order.def
        PROFILE minimal
        OUT_VARIABLE gui_child_order_fixture)

    forever95_add_qemu_test(
        NAME gui.child_order
        APP "${gui_child_order_fixture}"
        LABELS "gui;win32"
        EXPECT
            "APP: entered"
            "CHECK: gui_child_order_made PASS"
            "CHECK: gui_child_order_lowered PASS"
            "CHECK: gui_child_order_shown PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The caption's icon once WM_SETICON gave a big icon and no small one: the
    # big one's small picture, as WordPad's document icon on Windows 95.
    forever95_build_pe_fixture(
        NAME app_gui_caption_icon
        SOURCE app_gui_caption_icon.c
        DEF kernel32_gui_caption_icon.def
        LIBRARIES user32_gui_caption_icon.def gdi32_gui_caption_icon.def
        PROFILE minimal
        OUT_VARIABLE gui_caption_icon_fixture)

    forever95_add_qemu_test(
        NAME gui.caption_icon
        APP "${gui_caption_icon_fixture}"
        LABELS "gui;win32"
        EXPECT
            "APP: entered"
            "CHECK: gui_caption_icon_class PASS"
            "CHECK: gui_caption_icon_big PASS"
            "CHECK: gui_caption_icon_asked PASS"
            "CHECK: gui_caption_icon_small PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # An SS_SIMPLE static with no text paints nothing over what its parent drew,
    # as the Color box's matrix shows inside one.
    forever95_build_pe_fixture(
        NAME app_gui_simple_static
        SOURCE app_gui_simple_static.c
        DEF kernel32_gui_simple_static.def
        LIBRARIES user32_gui_simple_static.def gdi32_gui_simple_static.def
        PROFILE minimal
        OUT_VARIABLE gui_simple_static_fixture)

    forever95_add_qemu_test(
        NAME gui.simple_static
        APP "${gui_simple_static_fixture}"
        LABELS "gui;win32"
        EXPECT
            "APP: entered"
            "CHECK: gui_simple_static_empty PASS"
            "CHECK: gui_simple_static_labelled PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Our OLE DLLs in ring 3 (ADR-251), on GUI kernels only: OLE32 imports USER32.
    forever95_build_pe_fixture(
        NAME app_ole_init
        SOURCE app_ole_init.c
        DEF kernel32_ole_init.def
        LIBRARIES ole32_ole_init.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_OLE_INIT_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_ole_shell_link
        SOURCE app_ole_shell_link.c
        DEF kernel32_ole_shell_link.def
        LIBRARIES ole32_ole_shell_link.def advapi32_ole_shell_link.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_OLE_SHELL_LINK_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_ole_guids
        SOURCE app_ole_guids.c
        DEF kernel32_ole_guids.def
        LIBRARIES advapi32_ole_guids.def ole32_ole_guids.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_OLE_GUIDS_FIXTURE)

    # ADR-251: our OLE32.DLL's start: OleInitialize counted per thread, the
    # task allocator over the process heap, and a stub reached twice, which
    # says so once and answers E_NOTIMPL; CoInitialize counting COM apart
    # from OLE, which OleInitialize brings with it.
    forever95_add_qemu_test(
        NAME ole.init
        APP "${FOREVER95_APP_OLE_INIT_FIXTURE}"
        LIBRARIES "${FOREVER95_OLE32_LIBRARY}"
        LABELS "ole;dll;win32"
        EXPECT
            "APP: entered"
            "CHECK: init_counts PASS"
            "CHECK: init_thread PASS"
            "CHECK: task_malloc PASS"
            "CHECK: task_memory PASS"
            "CHECK: stub_answer PASS"
            "CHECK: stack_balance PASS"
            "CHECK: init_com PASS"
            "DLL_STUB: OLE32!StgIsStorageFile"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-289: the shell's link class, which our OLE32.DLL serves while the
    # registry names SHELL32.DLL its server, driven as an installer's Start
    # menu helper drives it: three links written as W1's are and read back.
    forever95_add_qemu_test(
        NAME ole.shell_link
        APP "${FOREVER95_APP_OLE_SHELL_LINK_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_MOUNT}" "${FOREVER95_OLE32_LIBRARY}"
        LABELS "ole;dll;win32;component"
        EXPECT
            "CHECK: volume_offered PASS"
            "APP: entered"
            "CHECK: shell_link_made PASS"
            "CHECK: shell_link_bytes PASS"
            "CHECK: shell_link_loaded PASS"
            "CHECK: shell_link_resolve PASS"
            "CHECK: shell_link_refused PASS"
            "CHECK: shell_link_server PASS"
            "CHECK: shell_link_description PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "DLL_STUB:"
            "APP: fault"
            "PANIC:")

    # ADR-251: our OLE32.DLL's GUIDs as text both ways and their refusals,
    # then a class the program registers: its ProgID both ways, its user
    # type's forms, its misc status by aspect, and TreatAs.
    forever95_add_qemu_test(
        NAME ole.guids
        APP "${FOREVER95_APP_OLE_GUIDS_FIXTURE}"
        LIBRARIES "${FOREVER95_OLE32_LIBRARY}"
        LABELS "ole;dll;win32"
        EXPECT
            "APP: entered"
            "CHECK: guids_written PASS"
            "CHECK: guids_read PASS"
            "CHECK: guids_refused PASS"
            "CHECK: prog_id PASS"
            "CHECK: user_type PASS"
            "CHECK: misc_status PASS"
            "CHECK: treat_as PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "DLL_STUB:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # The OLE32 calls RICHED32 and Windows 95's OLEDLG import: CoIsOle1Class and
    # IsValidInterface (PROVISIONAL), and a stub that says so.
    forever95_build_pe_fixture(
        NAME app_ole_wordpad
        SOURCE app_ole_wordpad.c
        DEF kernel32_ole_wordpad.def
        LIBRARIES advapi32_ole_wordpad.def ole32_ole_wordpad.def user32_ole_wordpad.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_OLE_WORDPAD_FIXTURE)

    forever95_add_qemu_test(
        NAME ole.wordpad
        APP "${FOREVER95_APP_OLE_WORDPAD_FIXTURE}"
        LIBRARIES "${FOREVER95_OLE32_LIBRARY}"
        LABELS "ole;dll;win32"
        EXPECT
            "APP: entered"
            "CHECK: ole_wordpad_ole1 PASS"
            "CHECK: ole_wordpad_interface PASS"
            "CHECK: ole_wordpad_stub PASS"
            "CHECK: ole_wordpad_create PASS"
            "CHECK: ole_wordpad_link PASS"
            "DLL_STUB: OLE32!OleConvertIStorageToOLESTREAMEx"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_build_pe_fixture(
        NAME app_ole_classes
        SOURCE app_ole_classes.c
        DEF kernel32_ole_classes.def
        LIBRARIES user32_ole_classes.def ole32_ole_classes.def
        RESOURCES app_ole_classes.rc
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_OLE_CLASSES_FIXTURE)

    # ADR-251: our OLE32.DLL's class objects within one process: a factory
    # of the program's own registered before and after OleInitialize, found,
    # used and revoked, a single-use one handed out once, external locks and
    # a disconnection, the thread's message filter, CoLoadLibrary, and
    # IsAccelerator over the program's own table.
    forever95_add_qemu_test(
        NAME ole.classes
        APP "${FOREVER95_APP_OLE_CLASSES_FIXTURE}"
        LIBRARIES "${FOREVER95_OLE32_LIBRARY}"
        LABELS "ole;dll;win32"
        EXPECT
            "APP: entered"
            "CHECK: registered PASS"
            "CHECK: found PASS"
            "CHECK: created PASS"
            "CHECK: single_use PASS"
            "CHECK: revoked PASS"
            "CHECK: external_locks PASS"
            "CHECK: message_filter PASS"
            "CHECK: load_library PASS"
            "CHECK: is_accelerator PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "DLL_STUB:"
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_build_pe_fixture(
        NAME app_ole_memory
        SOURCE app_ole_memory.c
        DEF kernel32_ole_memory.def
        LIBRARIES ole32_ole_memory.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_OLE_MEMORY_FIXTURE)

    # ADR-251: our OLE32.DLL's streams and lock bytes over Global memory: a
    # stream written, read, sought, cut and cloned, the block freed with the
    # last clone; a block of the program's own read and left to it; CopyTo;
    # lock bytes written past their end, read and cut.
    forever95_add_qemu_test(
        NAME ole.memory
        APP "${FOREVER95_APP_OLE_MEMORY_FIXTURE}"
        LIBRARIES "${FOREVER95_OLE32_LIBRARY}"
        LABELS "ole;dll;win32"
        EXPECT
            "APP: entered"
            "CHECK: stream_written PASS"
            "CHECK: stream_read PASS"
            "CHECK: stream_resized PASS"
            "CHECK: stream_cloned PASS"
            "CHECK: own_block PASS"
            "CHECK: copied_to PASS"
            "CHECK: own_block_left PASS"
            "CHECK: lock_bytes PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "DLL_STUB:"
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_build_pe_fixture(
        NAME app_ole_data
        SOURCE app_ole_data.c
        DEF kernel32_ole_data.def
        LIBRARIES user32_ole_data.def gdi32_ole_data.def ole32_ole_data.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_OLE_DATA_FIXTURE)

    # ADR-251: our OLE32.DLL's data copied by its format, a block, a bitmap and
    # a palette, and media freed by their kind or left to their releasing
    # object.
    forever95_add_qemu_test(
        NAME ole.data
        APP "${FOREVER95_APP_OLE_DATA_FIXTURE}"
        LIBRARIES "${FOREVER95_OLE32_LIBRARY}"
        LABELS "ole;dll;win32"
        EXPECT
            "APP: entered"
            "CHECK: data_block PASS"
            "CHECK: data_bitmap PASS"
            "CHECK: data_palette PASS"
            "CHECK: data_picture PASS"
            "CHECK: data_released PASS"
            "CHECK: data_held PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "DLL_STUB:"
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_build_pe_fixture(
        NAME app_ole_storage
        SOURCE app_ole_storage.c
        DEF kernel32_ole_storage.def
        LIBRARIES user32_ole_storage.def ole32_ole_storage.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_OLE_STORAGE_FIXTURE)

    # ADR-251: our OLE32.DLL's storages in memory, as MFC makes one for Copy:
    # streams and a storage in one, names in any case and refused ones,
    # enumerated, renamed, copied, moved and destroyed while open; the class,
    # user type and convert flag OLE keeps in a storage; the tree found again
    # on the same lock bytes.
    forever95_add_qemu_test(
        NAME ole.storage
        APP "${FOREVER95_APP_OLE_STORAGE_FIXTURE}"
        LIBRARIES "${FOREVER95_OLE32_LIBRARY}"
        LABELS "ole;dll;win32"
        EXPECT
            "APP: entered"
            "CHECK: storage_made PASS"
            "CHECK: storage_names PASS"
            "CHECK: storage_enumerated PASS"
            "CHECK: storage_renamed PASS"
            "CHECK: storage_class PASS"
            "CHECK: storage_user_type PASS"
            "CHECK: storage_convert PASS"
            "CHECK: storage_copied PASS"
            "CHECK: storage_moved PASS"
            "CHECK: storage_reopened PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "DLL_STUB:"
            "PANIC:"
            "CPU_EXCEPTION:")

    foreach(role 1 2)
        forever95_build_pe_fixture(
            NAME app_ole_clipboard_${role}
            SOURCE app_ole_clipboard.c
            DEF kernel32_ole_clipboard_${role}.def
            LIBRARIES user32_ole_clipboard_${role}.def gdi32_ole_clipboard_${role}.def
                      ole32_ole_clipboard_${role}.def
            DEFINES ROLE=${role}
            PROFILE minimal
            OUT_VARIABLE ole_clipboard_fixture_${role})
    endforeach()

    # ADR-251: OLE's clipboard over USER32's, between two processes. The
    # first sets a data object of its own, whose blocks and bitmap are put on
    # USER32's clipboard at once and whose metafile and storage are never
    # asked for; it reads them back, and lets its object go when another
    # thread empties the clipboard, when it flushes it, and at its last
    # OleUninitialize, the data staying. The second reads what was left.
    forever95_add_qemu_test(
        NAME ole.clipboard
        APP "${ole_clipboard_fixture_1}"
        NEXT_APP "${ole_clipboard_fixture_2}"
        LIBRARIES "${FOREVER95_OLE32_LIBRARY}"
        LABELS "ole;gui;win32"
        EXPECT
            "TEST_BEGIN: ole.clipboard"
            "CHECK: ole_clip_programs_exited PASS"
            "CHECK: ole_clip_set PASS"
            "CHECK: ole_clip_rendered PASS"
            "CHECK: ole_clip_read_back PASS"
            "CHECK: ole_clip_emptied_elsewhere PASS"
            "CHECK: ole_clip_flushed PASS"
            "CHECK: ole_clip_uninitialized PASS"
            "CHECK: ole_clip_read PASS"
            "CHECK: clip_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "DLL_STUB:"
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    forever95_build_pe_fixture(
        NAME app_ole_objects
        SOURCE app_ole_objects.c
        DEF kernel32_ole_objects.def
        LIBRARIES user32_ole_objects.def ole32_ole_objects.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_OLE_OBJECTS_FIXTURE)

    # ADR-251: what OLE32 lends a server: file, item and composite monikers;
    # the running object table, as MFC registers a document's file in it; a
    # bind context; the two advise holders; a window's drop target; the
    # running-state calls with and without IRunnableObject. DoDragDrop is a
    # stub: it says so once and answers DRAGDROP_S_CANCEL.
    forever95_add_qemu_test(
        NAME ole.objects
        APP "${FOREVER95_APP_OLE_OBJECTS_FIXTURE}"
        LIBRARIES "${FOREVER95_OLE32_LIBRARY}"
        LABELS "ole;dll;win32"
        EXPECT
            "APP: entered"
            "CHECK: monikers PASS"
            "CHECK: running_table PASS"
            "CHECK: bind_context PASS"
            "CHECK: ole_advise_holder PASS"
            "CHECK: data_advise_holder PASS"
            "CHECK: drop_target PASS"
            "CHECK: running_state PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-258: a drag within one process through our OLE32.DLL's DoDragDrop,
    # the mouse moved and let go by a second thread while it runs; let go over
    # a second copy's window, whose target is another process's, nothing drops.
    forever95_build_pe_fixture(
        NAME app_ole_drag
        SOURCE app_ole_drag.c
        DEF kernel32_ole_drag.def
        LIBRARIES user32_ole_drag.def ole32_ole_drag.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_OLE_DRAG_FIXTURE)

    forever95_add_qemu_test(
        NAME ole.drag
        APP "${FOREVER95_APP_OLE_DRAG_FIXTURE}"
        LIBRARIES "${FOREVER95_OLE32_LIBRARY}"
        LABELS "ole;dll;win32;gui"
        EXPECT
            "APP: entered"
            "CHECK: drag_dropped PASS"
            "CHECK: drag_cancelled PASS"
            "CHECK: drag_nowhere PASS"
            "CHECK: drag_other PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "DLL_STUB:"
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_build_pe_fixture(
        NAME app_ole_automation
        SOURCE app_ole_automation.c
        DEF kernel32_ole_automation.def
        LIBRARIES oleaut32_ole_automation.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_OLE_AUTOMATION_FIXTURE)

    # ADR-251: our OLEAUT32.DLL, over our OLE32.DLL: BSTRs, VARIANTs copied
    # by value and by reference, a thread's error object, and a stub of what
    # only automation reaches.
    forever95_add_qemu_test(
        NAME ole.automation
        APP "${FOREVER95_APP_OLE_AUTOMATION_FIXTURE}"
        LIBRARIES "${FOREVER95_OLE32_LIBRARY}" "${FOREVER95_OLEAUT32_LIBRARY}"
        LABELS "ole;dll;win32"
        EXPECT
            "APP: entered"
            "CHECK: bstr PASS"
            "CHECK: variant PASS"
            "CHECK: variant_by_reference PASS"
            "CHECK: error_info PASS"
            "CHECK: automation_stub PASS"
            "CHECK: automation_ordinals PASS"
            "DLL_STUB: OLEAUT32!SafeArrayCreate"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "PANIC:"
            "CPU_EXCEPTION:")

    forever95_build_pe_fixture(
        NAME app_ole_dialogs
        SOURCE app_ole_dialogs.c
        DEF kernel32_ole_dialogs.def
        LIBRARIES oledlg_ole_dialogs.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_OLE_DIALOGS_FIXTURE)

    # ADR-251: our OLEDLG.DLL, its twelve exports at Windows 95's ordinals, as
    # MFC's dialog layer imports them, and its boxes, none built, answering
    # as if cancelled; each says so once.
    forever95_add_qemu_test(
        NAME ole.dialogs
        APP "${FOREVER95_APP_OLE_DIALOGS_FIXTURE}"
        LIBRARIES "${FOREVER95_OLEDLG_LIBRARY}"
        LABELS "ole;dll;win32"
        EXPECT
            "APP: entered"
            "CHECK: dialogs_ordinals PASS"
            "CHECK: dialogs_cancelled PASS"
            "DLL_STUB: OLEDLG!OleUIBusyA"
            "DLL_STUB: OLEDLG!OleUIAddVerbMenuA"
            "DLL_STUB: OLEDLG!OleUIPromptUserA"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # Every GUI operation declares the synchronization classes it may use,
    # and the gateway stops the kernel when one does something else: here a
    # query that blocks.
    forever95_build_pe_fixture(
        NAME app_gui_class_probe
        SOURCE app_gui_class_probe.c
        DEF kernel32_exit.def
        PROFILE minimal
        OUT_VARIABLE gui_class_probe_fixture)

    # Windows are created, refused, shown and destroyed the ways Windows 95
    # was measured doing it, as a program sees it from its window procedure.
    forever95_build_pe_fixture(
        NAME app_gui_create
        SOURCE app_gui_create.c
        DEF kernel32_gui.def
        LIBRARIES user32_create.def
        PROFILE minimal
        OUT_VARIABLE gui_create_fixture)

    forever95_add_qemu_test(
        NAME gui.create
        ALSO_CPU 486
        APP "${gui_create_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.create"
            "CHECK: thread_exited PASS"
            "CHECK: gui_create_order PASS"
            "CHECK: gui_create_struct PASS"
            "CHECK: gui_nccreate_refused PASS"
            "CHECK: gui_create_failed PASS"
            "CHECK: gui_destroy_in_create PASS"
            "CHECK: gui_class_rules PASS"
            "CHECK: gui_show PASS"
            "CHECK: gui_title PASS"
            "CHECK: gui_defaults PASS"
            "CHECK: gui_destroy PASS"
            "CHECK: gui_stale PASS"
            "CHECK: gui_close_destroys PASS"
            "CHECK: gui_cursors PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A local class is its module's (ADR-236): the program and CLSMOD.DLL each
    # register SAMECLASS and get their own; a global one serves the others.
    forever95_build_pe_library(
        NAME CLSMOD.DLL
        SOURCE lib_class_module.c
        EXPORTS lib_class_module.def
        DEF kernel32_class_module_lib.def
        LIBRARIES user32_class_module_lib.def
        OUT_VARIABLE class_module_library)
    forever95_build_pe_fixture(
        NAME app_class_module
        SOURCE app_class_module.c
        DEF kernel32_class_module.def
        LIBRARIES user32_class_module.def lib_class_module_app.def
        PROFILE minimal
        OUT_VARIABLE class_module_fixture)

    forever95_add_qemu_test(
        NAME gui.class_module
        APP "${class_module_fixture}"
        LIBRARIES "${class_module_library}"
        LABELS "gui;win32;dll"
        EXPECT
            "TEST_BEGIN: gui.class_module"
            "CHECK: class_module_both PASS"
            "CHECK: class_module_own PASS"
            "CHECK: class_module_info PASS"
            "CHECK: class_module_global PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Messages come out in Windows 95's order, timers fire and coalesce, and
    # a thread waiting in GetMessageA wakes for another thread's post.
    forever95_build_pe_fixture(
        NAME app_gui_messages
        SOURCE app_gui_messages.c
        DEF kernel32_gui_messages.def
        LIBRARIES user32_messages.def
        PROFILE minimal
        OUT_VARIABLE gui_messages_fixture)

    forever95_add_qemu_test(
        NAME gui.messages
        ALSO_CPU 486
        APP "${gui_messages_fixture}"
        LABELS "gui;win32;sched"
        EXPECT
            "TEST_BEGIN: gui.messages"
            "CHECK: thread_exited PASS"
            "CHECK: gui_timer_ids PASS"
            "CHECK: gui_posted_then_quit PASS"
            "CHECK: gui_timer_fires PASS"
            "CHECK: gui_timer_proc PASS"
            "CHECK: gui_woken PASS"
            "CHECK: gui_refusals PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A careless program's bad pointers and stale handles are refused, and a
    # message a refused GetMessageA could not deliver is still there.
    forever95_build_pe_fixture(
        NAME app_gui_edges
        SOURCE app_gui_edges.c
        DEF kernel32_gui.def
        LIBRARIES user32_edges.def gdi32_edges.def
        PROFILE minimal
        OUT_VARIABLE gui_edges_fixture)

    forever95_add_qemu_test(
        NAME gui.edges
        APP "${gui_edges_fixture}"
        LABELS "gui;win32;negative"
        EXPECT
            "TEST_BEGIN: gui.edges"
            "CHECK: thread_exited PASS"
            "CHECK: gui_edge_bad_msg PASS"
            "CHECK: gui_edge_painted PASS"
            "CHECK: gui_edge_stale_dc PASS"
            "CHECK: gui_edge_refused PASS"
            "CHECK: gui_edge_outside PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # TG27: what a program asks about its own windows, and the calls no probe
    # of Windows 95 reached: SetCapture, ReleaseCapture, ScreenToClient and
    # PeekMessageA's PM_NOREMOVE, and the GDI32 calls Windows 95's Calculator
    # needs that no probe measured: SetBkColor and GetSysColorBrush.
    forever95_build_pe_fixture(
        NAME app_gui_queries
        SOURCE app_gui_queries.c
        DEF kernel32_gui.def
        LIBRARIES user32_queries.def gdi32_queries.def
        PROFILE minimal
        OUT_VARIABLE gui_queries_fixture)

    forever95_add_qemu_test(
        NAME gui.queries
        ALSO_CPU 486
        APP "${gui_queries_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.queries"
            "CHECK: thread_exited PASS"
            "CHECK: gui_query_capture PASS"
            "CHECK: gui_query_map PASS"
            "CHECK: gui_query_peek PASS"
            "CHECK: gui_query_update PASS"
            "CHECK: gui_query_class PASS"
            "CHECK: gui_query_call PASS"
            "CHECK: gui_query_names PASS"
            "CHECK: gui_query_gdi PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A text box's own scroll bars clicked and dragged by the host, through
    # the router, the box's procedure and the bar's loop.
    # A child's size box sizes its window (ADR-155): the grip program's box,
    # whose bars meet at its window's client corner as Notepad's do, dragged
    # 40 right and 30 down from that box.
    forever95_build_pe_fixture(
        NAME app_grip
        SOURCE app_grip.c
        DEF kernel32_gui.def
        LIBRARIES user32_grip.def
        PROFILE minimal
        OUT_VARIABLE grip_fixture)
    forever95_add_qemu_test(
        NAME gui.grip
        DIRECT
        ALSO_CPU 486
        APP "${grip_fixture}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/grip.script"
        LABELS "gui;input;win32"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=grip"
            "GUI_FRAME_HASH: scene=grip fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_GRIP_SHA256}"
            "CHECK: click_program_exited PASS"
            "APP_EXIT: 0"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.grip_screendump
        APP "${grip_fixture}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/grip.script"
        SCREENDUMP "${FOREVER95_SCENE_GRIP_SHA256}"
        LABELS "gui;gfx;input;win32"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_FRAME_READY: scene=grip"
            "APP_EXIT: 0"
            "GUI_FRAME_HASH: scene=grip fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_GRIP_SHA256}"
        REJECT ${FOREVER95_W95T_REJECT})

    forever95_build_pe_fixture(
        NAME app_memo_scroll
        SOURCE app_memo_scroll.c
        DEF kernel32_gui.def
        LIBRARIES user32_memo_scroll.def
        PROFILE minimal
        OUT_VARIABLE memo_scroll_fixture)

    # Two lines down, a page down and the thumb dragged to line 16 of 30,
    # then a character to the right. The bars' line says so, and the frame
    # was looked at before it was pinned.
    set(FOREVER95_SCENE_MEMO_SCROLL_SHA256
        "ee9de684e58b8dab2751590227ac6e84f2cdf7add91216e72e445abaa6c79fb6")
    set(memo_scrolled "GUI_CHILD_SCROLL: id=0000000F v=0,29,6,15 h=0,204,182,7")
    forever95_add_qemu_test(
        NAME gui.memo_scroll
        DIRECT
        ALSO_CPU 486
        APP "${memo_scroll_fixture}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/memo_scroll.script"
        LABELS "gui;input;win32"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=scroll"
            "${memo_scrolled}"
            "GUI_FRAME_HASH: scene=memo_scroll fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_MEMO_SCROLL_SHA256}"
            "CHECK: click_program_exited PASS"
            "APP_EXIT: 0"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.memo_scroll_screendump
        APP "${memo_scroll_fixture}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/memo_scroll.script"
        SCREENDUMP "${FOREVER95_SCENE_MEMO_SCROLL_SHA256}"
        LABELS "gui;gfx;input;win32"
        EXPECT
            "GUI: desktop multiboot-fb"
            "${memo_scrolled}"
            "GUI_FRAME_READY: scene=memo_scroll"
            "APP_EXIT: 0"
        REJECT ${FOREVER95_W95T_REJECT})

    # A text box's context menu worked with the host's right button: Select
    # All and Copy, each from the menu a right click opens, a click at the
    # end, then one more right click that leaves the menu open, Undo grayed
    # with nothing changed. The frame was looked at before it was pinned.
    forever95_build_pe_fixture(
        NAME app_edit_context
        SOURCE app_edit_context.c
        DEF kernel32_gui.def
        LIBRARIES user32_edit_context.def
        PROFILE minimal
        OUT_VARIABLE edit_context_fixture)

    set(FOREVER95_SCENE_EDIT_CONTEXT_SHA256
        "7ddfbaa68b40696a3823572578cb3c89fb1b74b0480af8e3bf533df808d065a5")
    set(edit_context_text "GUI_CHILD_TEXT: id=0000000F text=alpha beta gamma")
    forever95_add_qemu_test(
        NAME gui.edit_context
        DIRECT
        ALSO_CPU 486
        APP "${edit_context_fixture}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/edit_context.script"
        LABELS "gui;input;win32"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=context"
            "${edit_context_text}"
            "GUI_FRAME_HASH: scene=edit_context fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_EDIT_CONTEXT_SHA256}"
            "CHECK: click_program_exited PASS"
            "APP_EXIT: 0"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.edit_context_screendump
        APP "${edit_context_fixture}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/edit_context.script"
        SCREENDUMP "${FOREVER95_SCENE_EDIT_CONTEXT_SHA256}"
        LABELS "gui;gfx;input;win32"
        EXPECT
            "GUI: desktop multiboot-fb"
            "${edit_context_text}"
            "GUI_FRAME_READY: scene=edit_context"
            "APP_EXIT: 0"
        REJECT ${FOREVER95_W95T_REJECT})

    # The keyboard's menu: Alt+Space typed in the text box opens its
    # parent's system menu, and Down selects Move; the frame is held with
    # the menu open, then Esc twice ends it. Pinned after looking at it.
    set(FOREVER95_SCENE_KEYBOARD_MENU_SHA256
        "e7d1070e7bcb2f9ae493dacbceb0c1ef73b731712b764ac1214ce7a6450bba5a")
    forever95_add_qemu_test(
        NAME gui.keyboard_menu
        DIRECT
        ALSO_CPU 486
        APP "${edit_context_fixture}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/keyboard_menu.script"
        LABELS "gui;input;win32"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=context"
            "GUI_FRAME_HASH: scene=keyboard_menu fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_KEYBOARD_MENU_SHA256}"
            "CHECK: click_program_exited PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT ${FOREVER95_W95T_REJECT})

    forever95_add_qemu_test(
        NAME gui.keyboard_menu_screendump
        APP "${edit_context_fixture}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/keyboard_menu.script"
        SCREENDUMP "${FOREVER95_SCENE_KEYBOARD_MENU_SHA256}"
        LABELS "gui;gfx;input;win32"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_FRAME_READY: scene=keyboard_menu"
            "APP_EXIT: 0"
        REJECT ${FOREVER95_W95T_REJECT})

    # F4: over the bare desktop the pointer is the desktop's. A program that
    # sets the hourglass at a key typed while the pointer rests there keeps it
    # to its own thread, and the screen shows the desktop's arrow (ADR-150,
    # PROVISIONAL: the screen's cursor cannot be read back). A Move chosen by
    # keys from there takes the pointer onto the window, and the screen then
    # shows that window's four-way arrow, as does a Size; each frame is held
    # inside its loop, which the suite's Escape ends.
    forever95_build_pe_fixture(
        NAME app_gui_cursor_key
        SOURCE app_gui_cursor_key.c
        DEF kernel32_gui.def
        LIBRARIES user32_cursor_key.def
        PROFILE minimal
        OUT_VARIABLE cursor_key_fixture)
    forever95_add_qemu_test(
        NAME gui.cursor_key
        SUITE gui.window
        DIRECT
        ALSO_CPU 486
        APP "${cursor_key_fixture}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/cursor_key.script"
        LABELS "gui;input;win32"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=busy"
            "GUI_FRAME_HASH: scene=window fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_CURSOR_KEY_SHA256}"
            ${window_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.cursor_key_screendump
        SUITE gui.window_screendump
        APP "${cursor_key_fixture}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/cursor_key.script"
        SCREENDUMP "${FOREVER95_SCENE_CURSOR_KEY_SHA256}"
        LABELS "gui;gfx;input;win32"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_TOP_WINDOW: title=busy"
            "GUI_FRAME_READY: scene=window"
            ${window_expect}
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.cursor_key_move
        SUITE gui.keyboard_menu
        DIRECT
        ALSO_CPU 486
        APP "${cursor_key_fixture}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/cursor_key_move.script"
        LABELS "gui;input;win32"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=busy"
            "GUI_FRAME_HASH: scene=keyboard_menu fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_CURSOR_KEY_MOVE_SHA256}"
            "CHECK: click_program_exited PASS"
            "APP_EXIT: 0"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.cursor_key_move_screendump
        SUITE gui.keyboard_menu_screendump
        APP "${cursor_key_fixture}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/cursor_key_move.script"
        SCREENDUMP "${FOREVER95_SCENE_CURSOR_KEY_MOVE_SHA256}"
        LABELS "gui;gfx;input;win32"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_FRAME_READY: scene=keyboard_menu"
            "APP_EXIT: 0"
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.cursor_key_size
        SUITE gui.keyboard_menu
        DIRECT
        ALSO_CPU 486
        APP "${cursor_key_fixture}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/cursor_key_size.script"
        LABELS "gui;input;win32"
        EXPECT
            "INPUT_READY:"
            "GUI_TOP_WINDOW: title=busy"
            "GUI_FRAME_HASH: scene=keyboard_menu fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_CURSOR_KEY_SIZE_SHA256}"
            "CHECK: click_program_exited PASS"
            "APP_EXIT: 0"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT ${FOREVER95_W95T_REJECT})
    forever95_add_qemu_test(
        NAME gui.cursor_key_size_screendump
        SUITE gui.keyboard_menu_screendump
        APP "${cursor_key_fixture}"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/cursor_key_size.script"
        SCREENDUMP "${FOREVER95_SCENE_CURSOR_KEY_SIZE_SHA256}"
        LABELS "gui;gfx;input;win32"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_FRAME_READY: scene=keyboard_menu"
            "APP_EXIT: 0"
        REJECT ${FOREVER95_W95T_REJECT})

    # NP3: a window's own scroll bars through the calls, each answer the one
    # Q23SCROL had from Windows 95, and the refusals no probe tried.
    forever95_build_pe_fixture(
        NAME app_gui_scroll
        SOURCE app_gui_scroll.c
        DEF kernel32_gui.def
        LIBRARIES user32_scroll.def
        PROFILE minimal
        OUT_VARIABLE gui_scroll_fixture)

    forever95_add_qemu_test(
        NAME gui.scroll_api
        ALSO_CPU 486
        APP "${gui_scroll_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.scroll_api"
            "CHECK: thread_exited PASS"
            "CHECK: gui_scroll_defaults PASS"
            "CHECK: gui_scroll_rules PASS"
            "CHECK: gui_scroll_shown PASS"
            "CHECK: gui_scroll_enable PASS"
            "CHECK: gui_scroll_hits PASS"
            "CHECK: gui_scroll_refused PASS"
            "CHECK: gui_scroll_old_size PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # NP4: one clipboard and two processes. The first holds every answer to
    # Q22MEMO's trace and leaves its text there with the clipboard open; the
    # second takes it over, reads it and empties it, which tells the first,
    # then cuts, copies and pastes in a single-line EDIT, as CALC's Copy does.
    foreach(role 1 2)
        forever95_build_pe_fixture(
            NAME app_clipboard_${role}
            SOURCE app_clipboard.c
            DEF kernel32_clipboard.def
            LIBRARIES user32_clipboard.def
            DEFINES ROLE=${role}
            PROFILE minimal
            OUT_VARIABLE clipboard_fixture_${role})
    endforeach()

    forever95_add_qemu_test(
        NAME gui.clipboard
        ALSO_CPU 486
        APP "${clipboard_fixture_1}"
        NEXT_APP "${clipboard_fixture_2}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.clipboard"
            "CHECK: clip_first_waited PASS"
            "CHECK: clip_programs_exited PASS"
            "CHECK: clip_rules PASS"
            "CHECK: clip_set PASS"
            "CHECK: clip_made PASS"
            "CHECK: clip_owner PASS"
            "CHECK: clip_told PASS"
            "CHECK: clip_held PASS"
            "CHECK: clip_read PASS"
            "CHECK: clip_emptied PASS"
            "CHECK: clip_kept PASS"
            "CHECK: clip_box PASS"
            "CHECK: clip_left PASS"
            "CHECK: clip_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # ADR-249: the formats other than text, between two processes. The first
    # puts a format of its own, a DIB and a palette, and reads its bytes and
    # the DIB's bitmap back; the second reads each into its own memory and
    # objects, then puts a bitmap, which is offered as a DIB after it.
    foreach(role 1 2)
        forever95_build_pe_fixture(
            NAME app_clip_formats_${role}
            SOURCE app_clip_formats.c
            DEF kernel32_clip_formats_${role}.def
            LIBRARIES user32_clip_formats.def gdi32_clip_formats_${role}.def
            DEFINES ROLE=${role}
            PROFILE minimal
            OUT_VARIABLE clip_formats_fixture_${role})
    endforeach()

    forever95_add_qemu_test(
        NAME gui.clipboard_formats
        ALSO_CPU 486
        APP "${clip_formats_fixture_1}"
        NEXT_APP "${clip_formats_fixture_2}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.clipboard_formats"
            "CHECK: formats_programs_exited PASS"
            "CHECK: formats_set PASS"
            "CHECK: formats_refused PASS"
            "CHECK: formats_order PASS"
            "CHECK: formats_bytes PASS"
            "CHECK: formats_bitmap PASS"
            "CHECK: formats_names PASS"
            "CHECK: formats_kept PASS"
            "CHECK: formats_read_bytes PASS"
            "CHECK: formats_palette PASS"
            "CHECK: formats_read_bitmap PASS"
            "CHECK: formats_dib PASS"
            "CHECK: formats_from_bitmap PASS"
            "CHECK: formats_emptied PASS"
            "CHECK: formats_read_names PASS"
            "CHECK: formats_many PASS"
            "CHECK: formats_big PASS"
            "CHECK: formats_long_text PASS"
            "CHECK: clip_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The scroll bar and the combo box's needs of the rest of the window system,
    # in two processes: a dialog left up by a program that ended keeps no slot
    # for its pixels; six list boxes at once; a template naming the scroll bar
    # and the combo box by their ordinals, and an icon static's icon by its
    # number; SB_CTL on a bar and on no bar; a sorted combo box's field; a
    # check box's focus rectangle; the size grip of a child whose bars meet
    # in its sizable window's corner; a client's pixels kept through a
    # maximize-like move and a restore.
    foreach(role 1 2)
        forever95_build_pe_fixture(
            NAME app_gui_controls_${role}
            SOURCE app_gui_controls.c
            DEF kernel32_gui.def
            LIBRARIES user32_controls.def gdi32_controls.def
            DEFINES ROLE=${role}
            PROFILE minimal
            OUT_VARIABLE gui_controls_fixture_${role})
    endforeach()

    forever95_add_qemu_test(
        NAME gui.controls
        ALSO_CPU 486
        APP "${gui_controls_fixture_1}"
        NEXT_APP "${gui_controls_fixture_2}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.controls"
            "CHECK: controls_programs_exited PASS"
            "CHECK: gui_controls_left_up PASS"
            "CHECK: gui_controls_bits PASS"
            "CHECK: gui_controls_lists PASS"
            "CHECK: gui_controls_template PASS"
            "CHECK: gui_controls_sb_ctl PASS"
            "CHECK: gui_controls_combo PASS"
            "CHECK: gui_controls_focus PASS"
            "CHECK: gui_controls_icon PASS"
            "CHECK: gui_controls_grip PASS"
            "CHECK: gui_controls_disabled PASS"
            "CHECK: gui_controls_initial_focus PASS"
            "CHECK: gui_controls_carry PASS"
            "CHECK: gui_controls_keep PASS"
            "CHECK: gui_controls_many PASS"
            "CHECK: gui_controls_icon_named PASS"
            "CHECK: gui_controls_page_focus PASS"
            "CHECK: gui_controls_label_row PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # TG27: SHELL32's about box and MessageBoxA, answered from the keyboard,
    # with nothing of Windows 95's to hold them to beyond Q21MBOX.
    # CharNextA, CharPrevA, RegisterWindowMessageA and wsprintfA, whose
    # caller pops the arguments itself.
    forever95_build_pe_fixture(
        NAME app_user_strings
        SOURCE app_user_strings.c
        DEF kernel32_last_error.def
        LIBRARIES user32_strings.def
        PROFILE minimal
        OUT_VARIABLE user_strings_fixture)

    forever95_add_qemu_test(
        NAME gui.strings
        ALSO_CPU 486
        APP "${user_strings_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.strings"
            "CHECK: thread_exited PASS"
            "CHECK: user_strings_char_steps PASS"
            "CHECK: user_strings_message_names PASS"
            "CHECK: user_strings_wsprintf PASS"
            "CHECK: user_strings_wvsprintf PASS"
            "CHECK: user_strings_last_error PASS"
            "CHECK: user_strings_stack_balance PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The window and dialog calls Notepad imports: window longs and
    # subclassing, items by id, the pointer, the child under a point, the
    # foreground, text with tabs, and EndDialog.
    forever95_build_pe_fixture(
        NAME app_user_windows
        SOURCE app_user_windows.c
        DEF kernel32_gui_errors.def
        LIBRARIES user32_windows.def gdi32_windows.def
        PROFILE minimal
        OUT_VARIABLE user_windows_fixture)

    forever95_add_qemu_test(
        NAME gui.windows
        ALSO_CPU 486
        APP "${user_windows_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.windows"
            "CHECK: thread_exited PASS"
            "CHECK: user_windows_longs PASS"
            "CHECK: user_windows_subclass PASS"
            "CHECK: user_windows_items PASS"
            "CHECK: user_windows_points PASS"
            "CHECK: user_windows_activation PASS"
            "CHECK: user_windows_tabs PASS"
            "CHECK: user_windows_end_dialog PASS"
            "CHECK: user_windows_queries PASS"
            "CHECK: user_windows_system_menu PASS"
            "CHECK: user_windows_walk PASS"
            "CHECK: user_windows_nested PASS"
            "CHECK: user_windows_owned PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The right and middle buttons, clicked through mouse_event as Q26RBTN
    # clicks them: their messages, key states and double clicks, a child's
    # notices and a border's non-client messages.
    forever95_build_pe_fixture(
        NAME app_right_click
        SOURCE app_right_click.c
        DEF kernel32_gui.def
        LIBRARIES user32_right_click.def
        PROFILE minimal
        OUT_VARIABLE gui_right_click_fixture)

    forever95_add_qemu_test(
        NAME gui.right_click
        ALSO_CPU 486
        APP "${gui_right_click_fixture}"
        LABELS "gui;win32;input"
        EXPECT
            "TEST_BEGIN: gui.right_click"
            "CHECK: thread_exited PASS"
            "CHECK: right_click_right PASS"
            "CHECK: right_click_middle PASS"
            "CHECK: right_click_key_state PASS"
            "CHECK: right_click_double PASS"
            "CHECK: right_click_child PASS"
            "CHECK: right_click_non_client PASS"
            "CHECK: right_click_context PASS"
            "CHECK: right_click_context_child PASS"
            "CHECK: right_click_context_only PASS"
            "CHECK: right_click_context_keys PASS"
            "CHECK: right_click_context_caption PASS"
            "CHECK: right_click_edit_undo PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The system menu, opened by a right press on the caption, by presses on
    # its icon and from the keyboard, and worked with keys, as Q27KMENU works
    # it, Move and Size from the keyboard included.
    forever95_build_pe_fixture(
        NAME app_system_menu
        SOURCE app_system_menu.c
        DEF kernel32_gui.def
        LIBRARIES user32_system_menu.def
        PROFILE minimal
        OUT_VARIABLE gui_system_menu_fixture)

    forever95_add_qemu_test(
        NAME gui.system_menu
        ALSO_CPU 486
        APP "${gui_system_menu_fixture}"
        LABELS "gui;win32;input"
        EXPECT
            "TEST_BEGIN: gui.system_menu"
            "CHECK: thread_exited PASS"
            "CHECK: system_menu_caption PASS"
            "CHECK: system_menu_icon PASS"
            "CHECK: system_menu_close PASS"
            "CHECK: system_menu_choice PASS"
            "CHECK: system_menu_states PASS"
            "CHECK: system_menu_keys PASS"
            "CHECK: system_menu_key_choice PASS"
            "CHECK: system_menu_key_ends PASS"
            "CHECK: system_menu_key_move PASS"
            "CHECK: system_menu_key_size PASS"
            "CHECK: system_menu_popup_char PASS"
            "CHECK: system_menu_own_popup PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A dialog worked with its mnemonics through IsDialogMessageA, laid out
    # as the Find box is: a check box, a radio button that starts its group,
    # a disabled button, a label that hands the focus on, and a push button.
    forever95_build_pe_fixture(
        NAME app_gui_dialog_keys
        SOURCE app_gui_dialog_keys.c
        DEF kernel32_gui.def
        LIBRARIES user32_dialog_keys.def
        PROFILE minimal
        OUT_VARIABLE gui_dialog_keys_fixture)

    forever95_add_qemu_test(
        NAME gui.dialog_keys
        ALSO_CPU 486
        APP "${gui_dialog_keys_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.dialog_keys"
            "CHECK: thread_exited PASS"
            "CHECK: dialog_keys_check PASS"
            "CHECK: dialog_keys_radio PASS"
            "CHECK: dialog_keys_label PASS"
            "CHECK: dialog_keys_disabled PASS"
            "CHECK: dialog_keys_push PASS"
            "CHECK: dialog_keys_group PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Notepad's printing calls with no printer, and CreateFontA's fourteen
    # arguments through the gate.
    forever95_build_pe_fixture(
        NAME app_gdi_print
        SOURCE app_gdi_print.c
        DEF kernel32_exit.def
        LIBRARIES user32_dc.def gdi32_print.def
        PROFILE minimal
        OUT_VARIABLE gdi_print_fixture)

    forever95_add_qemu_test(
        NAME gui.gdi_print
        ALSO_CPU 486
        APP "${gdi_print_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.gdi_print"
            "CHECK: thread_exited PASS"
            "CHECK: gdi_print_font PASS"
            "CHECK: gdi_print_charset PASS"
            "CHECK: gdi_print_mapping PASS"
            "CHECK: gdi_print_printer PASS"
            "CHECK: gdi_print_stack_balance PASS"
            "CHECK: gdi_print_objects PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Bitmaps and memory DCs as a program uses them (F1, Q34BMP's rules): one
    # bit per rule, and what the program leaves behind given back at its end.
    forever95_build_pe_fixture(
        NAME app_gui_bitmaps
        SOURCE app_gui_bitmaps.c
        DEF kernel32_gui.def
        LIBRARIES user32_bitmaps.def gdi32_bitmaps.def
        PROFILE minimal
        OUT_VARIABLE gui_bitmaps_fixture)

    forever95_add_qemu_test(
        NAME gui.bitmaps
        ALSO_CPU 486
        APP "${gui_bitmaps_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.bitmaps"
            "CHECK: thread_exited PASS"
            "CHECK: bitmaps_memory_dc PASS"
            "CHECK: bitmaps_create PASS"
            "CHECK: bitmaps_draw PASS"
            "CHECK: bitmaps_blit PASS"
            "CHECK: bitmaps_section PASS"
            "CHECK: bitmaps_dibs PASS"
            "CHECK: bitmaps_brushes PASS"
            "CHECK: bitmaps_palette PASS"
            "CHECK: bitmaps_limits PASS"
            "CHECK: bitmaps_stack_balance PASS"
            "CHECK: bitmaps_core PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Icons and cursors as a program uses them (F4, Q37ICON's rules): one bit
    # per rule, and the icons the program leaves given back at its end.
    forever95_build_pe_fixture(
        NAME app_gui_icons
        SOURCE app_gui_icons.c
        DEF kernel32_gui.def
        LIBRARIES user32_icons.def gdi32_icons.def
        PROFILE minimal
        OUT_VARIABLE gui_icons_fixture)

    forever95_add_qemu_test(
        NAME gui.icons
        ALSO_CPU 486
        APP "${gui_icons_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.icons"
            "CHECK: thread_exited PASS"
            "CHECK: icons_system PASS"
            "CHECK: icons_create PASS"
            "CHECK: icons_copy PASS"
            "CHECK: icons_load PASS"
            "CHECK: icons_destroy PASS"
            "CHECK: icons_class PASS"
            "CHECK: icons_draw PASS"
            "CHECK: icons_stack_balance PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Region objects as a program uses them (F3, Q36RGN's answers): one bit per
    # rule, and the regions the program leaves given back at its end.
    forever95_build_pe_fixture(
        NAME app_gui_regions
        SOURCE app_gui_regions.c
        DEF kernel32_exit.def
        LIBRARIES gdi32_regions.def
        PROFILE minimal
        OUT_VARIABLE gui_regions_fixture)

    forever95_add_qemu_test(
        NAME gui.regions
        ALSO_CPU 486
        APP "${gui_regions_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.regions"
            "CHECK: thread_exited PASS"
            "CHECK: regions_create PASS"
            "CHECK: regions_data PASS"
            "CHECK: regions_combine PASS"
            "CHECK: regions_tests PASS"
            "CHECK: regions_large PASS"
            "CHECK: regions_objects PASS"
            "CHECK: regions_stack_balance PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A DC's state as a program changes and keeps it (F3, Q36RGN's savedc and
    # origin): SaveDC's levels, the two origins, and SetROP2's mixes drawn.
    forever95_build_pe_fixture(
        NAME app_gui_dc_state
        SOURCE app_gui_dc_state.c
        DEF kernel32_exit.def
        LIBRARIES user32_dc_state.def gdi32_dc_state.def
        PROFILE minimal
        OUT_VARIABLE gui_dc_state_fixture)

    forever95_add_qemu_test(
        NAME gui.dc_state
        ALSO_CPU 486
        APP "${gui_dc_state_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.dc_state"
            "CHECK: thread_exited PASS"
            "CHECK: dc_state_levels PASS"
            "CHECK: dc_state_origins PASS"
            "CHECK: dc_state_mixes PASS"
            "CHECK: dc_state_stack_balance PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Clip regions as a program uses them (F3, Q36RGN's clip and savedc): one
    # bit per rule, and a clip and a saved level left in a DC given back at
    # the program's end.
    forever95_build_pe_fixture(
        NAME app_gui_clip
        SOURCE app_gui_clip.c
        DEF kernel32_gui.def
        LIBRARIES user32_clip.def gdi32_clip.def
        PROFILE minimal
        OUT_VARIABLE gui_clip_fixture)

    forever95_add_qemu_test(
        NAME gui.clip
        ALSO_CPU 486
        APP "${gui_clip_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.clip"
            "CHECK: thread_exited PASS"
            "CHECK: clip_none PASS"
            "CHECK: clip_select PASS"
            "CHECK: clip_cut PASS"
            "CHECK: clip_null PASS"
            "CHECK: clip_device PASS"
            "CHECK: clip_ellipse PASS"
            "CHECK: clip_window PASS"
            "CHECK: clip_stack_balance PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Update regions as a program sees them (F3, Q36RGN's update): one bit
    # per rule.
    forever95_build_pe_fixture(
        NAME app_gui_update
        SOURCE app_gui_update.c
        DEF kernel32_gui.def
        LIBRARIES user32_update.def gdi32_update.def
        PROFILE minimal
        OUT_VARIABLE gui_update_fixture)

    forever95_add_qemu_test(
        NAME gui.update
        ALSO_CPU 486
        APP "${gui_update_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.update"
            "CHECK: thread_exited PASS"
            "CHECK: update_two PASS"
            "CHECK: update_valid PASS"
            "CHECK: update_ellipse PASS"
            "CHECK: update_paint PASS"
            "CHECK: update_erase PASS"
            "CHECK: update_redraw PASS"
            "CHECK: update_scroll PASS"
            "CHECK: update_stack_balance PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Fonts as a program uses them (F2, Q35FONT's rules): one bit per rule, and
    # a font left selected given back at the program's end. A local assets
    # build has Windows 95's own faces, which the program is told of.
    set(gui_fonts_arguments "")
    if(FOREVER95_WIN95_FONTS)
        set(gui_fonts_arguments "win95")
    endif()
    # G1: the games' drawing calls, as Q53GAME saw Windows 95 answer them.
    forever95_build_pe_fixture(
        NAME app_gui_gamegdi
        SOURCE app_gui_gamegdi.c
        DEF kernel32_gamegdi.def
        LIBRARIES user32_gamegdi.def gdi32_gamegdi.def
        RESOURCES app_gui_gamegdi.rc
        PROFILE minimal
        OUT_VARIABLE gui_gamegdi_fixture)

    forever95_add_qemu_test(
        NAME gui.gamegdi
        ALSO_CPU 486
        APP "${gui_gamegdi_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.gamegdi"
            "CHECK: thread_exited PASS"
            "CHECK: gamegdi_information PASS"
            "CHECK: gamegdi_origins PASS"
            "CHECK: gamegdi_flash PASS"
            "CHECK: gamegdi_dda PASS"
            "CHECK: gamegdi_stack_balance PASS"
            "CHECK: gamegdi_bitmaps PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:")

    forever95_build_pe_fixture(
        NAME app_gui_fonts
        SOURCE app_gui_fonts.c
        DEF kernel32_fonts.def
        LIBRARIES user32_fonts.def gdi32_fonts.def
        PROFILE minimal
        OUT_VARIABLE gui_fonts_fixture)

    # ADR-285: GDI's text calls past 256 bytes: a 277-character extent whole
    # (Q102WTXT), the end of a 1,000-character TextOutA, 300 advances, and
    # TabbedTextOutA's 400 characters.
    forever95_build_pe_fixture(
        NAME app_text_long
        SOURCE app_text_long.c
        DEF kernel32_text_long.def
        LIBRARIES user32_text_long.def gdi32_text_long.def
        PROFILE minimal
        GUI
        OUT_VARIABLE text_long_fixture)

    forever95_add_qemu_test(
        NAME gui.text_long
        APP "${text_long_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.text_long"
            "CHECK: thread_exited PASS"
            "CHECK: text_long_extent PASS"
            "CHECK: text_long_drawn PASS"
            "CHECK: text_long_dx PASS"
            "CHECK: text_long_tabbed PASS"
            "CHECK: text_long_break_blank PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    forever95_add_qemu_test(
        NAME gui.fonts
        ALSO_CPU 486
        APP "${gui_fonts_fixture}"
        ARGS "${gui_fonts_arguments}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.fonts"
            "CHECK: thread_exited PASS"
            "CHECK: fonts_create PASS"
            "CHECK: fonts_metrics PASS"
            "CHECK: fonts_extents PASS"
            "CHECK: fonts_mapping PASS"
            "CHECK: fonts_draw PASS"
            "CHECK: fonts_align PASS"
            "CHECK: fonts_ext_text PASS"
            "CHECK: fonts_enum PASS"
            "CHECK: fonts_enum_fonts PASS"
            "CHECK: fonts_delete PASS"
            "CHECK: fonts_stock PASS"
            "CHECK: fonts_tabs PASS"
            "CHECK: fonts_stack_balance PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Notepad's SHELL32 calls: nothing can be started or dropped.
    forever95_build_pe_fixture(
        NAME app_shell
        SOURCE app_shell.c
        DEF kernel32_gui.def
        LIBRARIES user32_shell.def shell32_files.def
        PROFILE minimal
        OUT_VARIABLE shell_fixture)

    forever95_add_qemu_test(
        NAME gui.shell
        ALSO_CPU 486
        APP "${shell_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.shell"
            "CHECK: thread_exited PASS"
            "CHECK: shell_execute PASS"
            "CHECK: shell_accept PASS"
            "CHECK: shell_no_drop PASS"
            "CHECK: shell_stack_balance PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Notepad's COMDLG32 calls: the dialogs cancelled with no error, no Find
    # box for a structure that names no owner, and GetFileTitleA; the Font
    # box's faces with and without CF_NOVECTORFONTS.
    forever95_build_pe_fixture(
        NAME app_comdlg
        SOURCE app_comdlg.c
        DEF kernel32_comdlg.def
        LIBRARIES comdlg32_notepad.def user32_comdlg.def gdi32_comdlg.def
        PROFILE minimal
        OUT_VARIABLE comdlg_fixture)

    forever95_add_qemu_test(
        NAME gui.comdlg
        ALSO_CPU 486
        APP "${comdlg_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.comdlg"
            "CHECK: thread_exited PASS"
            "CHECK: comdlg_cancelled PASS"
            "CHECK: comdlg_find PASS"
            "CHECK: comdlg_title PASS"
            "CHECK: comdlg_stack_balance PASS"
            "CHECK: comdlg_no_printer PASS"
            "CHECK: comdlg_type_keys PASS"
            "CHECK: comdlg_font_faces PASS"
            "CHECK: comdlg_sample_framed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A multi-line EDIT made as Notepad makes its own, told what Q22MEMO told
    # Windows 95's: its text past any title, its lines, its selection,
    # typing and its limit, its flags, its font and rect, and EM_FMTLINES in
    # a box that wraps. The parent counts what the box tells it.
    forever95_build_pe_fixture(
        NAME app_memo
        SOURCE app_memo.c
        DEF kernel32_gui.def
        LIBRARIES user32_memo.def gdi32_stock.def
        PROFILE minimal
        OUT_VARIABLE memo_fixture)

    forever95_add_qemu_test(
        NAME gui.memo
        ALSO_CPU 486
        APP "${memo_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.memo"
            "CHECK: thread_exited PASS"
            "CHECK: memo_text PASS"
            "CHECK: memo_lines PASS"
            "CHECK: memo_selection PASS"
            "CHECK: memo_typing PASS"
            "CHECK: memo_flags PASS"
            "CHECK: memo_font_rect PASS"
            "CHECK: memo_format_lines PASS"
            "CHECK: memo_bars PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The same box worked with its own keys through a message loop, as
    # Q22MEMO worked Windows 95's: typing and deleting across lines, the
    # arrows with Ctrl and Shift, the page keys, the clipboard keys and
    # messages, EM_REPLACESEL and EM_UNDO. The parent counts the box's
    # notifications and how often it asks for its colours.
    forever95_build_pe_fixture(
        NAME app_memo_keys
        SOURCE app_memo_keys.c
        DEF kernel32_gui.def
        LIBRARIES user32_memo_keys.def gdi32_stock.def
        PROFILE minimal
        OUT_VARIABLE memo_keys_fixture)

    forever95_add_qemu_test(
        NAME gui.memo_keys
        ALSO_CPU 486
        APP "${memo_keys_fixture}"
        LABELS "gui;win32;input"
        EXPECT
            "TEST_BEGIN: gui.memo_keys"
            "CHECK: thread_exited PASS"
            "CHECK: memo_keys_type PASS"
            "CHECK: memo_keys_delete PASS"
            "CHECK: memo_keys_moves PASS"
            "CHECK: memo_keys_words PASS"
            "CHECK: memo_keys_shift PASS"
            "CHECK: memo_keys_pages PASS"
            "CHECK: memo_keys_clipboard PASS"
            "CHECK: memo_keys_undo PASS"
            "CHECK: memo_keys_messages PASS"
            "CHECK: memo_keys_draws PASS"
            "CHECK: memo_keys_scrolling PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The same box worked with mouse_event, aimed at its cells as Q22MEMO
    # aimed: clicks, drags, Shift+click and double clicks. Then double
    # clicks in the router: a third, a late and a distant press, a push
    # button clicked twice quickly, and the caption maximizing and restoring.
    forever95_build_pe_fixture(
        NAME app_memo_mouse
        SOURCE app_memo_mouse.c
        DEF kernel32_gui_sleep.def
        LIBRARIES user32_memo_mouse.def gdi32_stock.def
        PROFILE minimal
        OUT_VARIABLE memo_mouse_fixture)

    forever95_add_qemu_test(
        NAME gui.memo_mouse
        ALSO_CPU 486
        APP "${memo_mouse_fixture}"
        LABELS "gui;win32;input"
        EXPECT
            "TEST_BEGIN: gui.memo_mouse"
            "CHECK: thread_exited PASS"
            "CHECK: memo_mouse_clicks PASS"
            "CHECK: memo_mouse_drags PASS"
            "CHECK: memo_mouse_double_clicks PASS"
            "CHECK: memo_mouse_timing PASS"
            "CHECK: memo_mouse_button PASS"
            "CHECK: memo_mouse_caption PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    forever95_build_pe_fixture(
        NAME app_gui_about
        SOURCE app_gui_about.c
        DEF kernel32_gui.def
        LIBRARIES user32_about.def shell32_about.def gdi32_about.def
        PROFILE minimal
        OUT_VARIABLE gui_about_fixture)

    forever95_add_qemu_test(
        NAME gui.about
        ALSO_CPU 486
        APP "${gui_about_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.about"
            "CHECK: thread_exited PASS"
            "CHECK: gui_about_answer PASS"
            "CHECK: gui_about_escape PASS"
            "CHECK: gui_about_enter PASS"
            "CHECK: gui_about_owner PASS"
            "CHECK: gui_about_dialog_class PASS"
            "CHECK: gui_about_long_text PASS"
            "CHECK: gui_about_icon PASS"
            "CHECK: gui_about_help_quiet PASS"
            "CHECK: gui_about_help_shown PASS"
            "CHECK: gui_about_prefix PASS"
            "CHECK: gui_about_widest PASS"
            "CHECK: gui_about_save_prompt PASS"
            "CHECK: gui_about_shell_box PASS"
            "CHECK: gui_about_shell_escape PASS"
            "CHECK: gui_about_box_owned PASS"
            "CHECK: gui_about_box_text PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # MVP-2 with Windows 95's own program twice: the lower copy, without
    # /auto, waits until it is asked to close; the upper one covers it
    # exactly and closes itself. With both windows at the same place, the
    # screen with both up and the screen once the lower one has repainted
    # are both scene B's pixels: nothing of the covered window shows through,
    # and the uncovered one draws itself back exactly.
    forever95_add_qemu_test(
        NAME gui.mvp2_u02paint
        DIRECT
        APP "${FOREVER95_W95T_U02PAINT}"
        NEXT_APP "${FOREVER95_W95T_U02PAINT}"
        NEXT_ARGS "/auto"
        LABELS "gui;gfx;process;historical"
        EXPECT
            "GUI_FRAME_HASH: scene=mvp2_u02_c fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_MVP1_SHA256}"
            "GUI_FRAME_HASH: scene=mvp2_u02_d fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_MVP1_SHA256}"
            "APP_STDOUT: W95T|U02PAINT|PASS"
            "CHECK: mvp2_upper_exit PASS"
            "CHECK: mvp2_rounds PASS"
            "CHECK: mvp2_lower_waited PASS"
            "CHECK: mvp2_scenes PASS"
            "CHECK: mvp2_close_requested PASS"
            "CHECK: mvp2_lower_exited PASS"
            "CHECK: mvp2_lower_exit PASS"
            "CHECK: thread_frames PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT ${FOREVER95_W95T_REJECT})

    # Two windows of one process through Q09EXPOS's steps: each step's
    # messages and paints are the ones Windows 95 gave it.
    forever95_build_pe_fixture(
        NAME app_gui_uncover
        SOURCE app_gui_uncover.c
        DEF kernel32_gui.def
        LIBRARIES user32_uncover.def
        PROFILE minimal
        OUT_VARIABLE gui_uncover_fixture)

    forever95_add_qemu_test(
        NAME gui.uncover
        ALSO_CPU 486
        APP "${gui_uncover_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.uncover"
            "CHECK: thread_exited PASS"
            "CHECK: gui_uncover_show_first PASS"
            "CHECK: gui_uncover_show_second PASS"
            "CHECK: gui_uncover_destroyed PASS"
            "CHECK: gui_uncover_moved_away PASS"
            "CHECK: gui_uncover_moved_back PASS"
            "CHECK: gui_uncover_hidden PASS"
            "CHECK: gui_uncover_hidden_gone PASS"
            "GUI_FRAME_HASH: scene=uncover fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_UNCOVER_SHA256}"
            "CHECK: gui_released PASS"
            "CHECK: frame_captured PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A program works its own mouse with mouse_event: placed absolutely and
    # moved relatively, a child and a button clicked, a press dragged off.
    forever95_build_pe_fixture(
        NAME app_gui_mouse
        SOURCE app_gui_mouse.c
        DEF kernel32_gui.def
        LIBRARIES user32_mouse.def
        PROFILE minimal
        OUT_VARIABLE gui_mouse_fixture)

    forever95_add_qemu_test(
        NAME gui.mouse_event
        ALSO_CPU 486
        APP "${gui_mouse_fixture}"
        LABELS "gui;win32;input"
        EXPECT
            "TEST_BEGIN: gui.mouse_event"
            "CHECK: gui_mouse_absolute PASS"
            "CHECK: gui_mouse_relative PASS"
            "CHECK: gui_mouse_parentnotify PASS"
            "CHECK: gui_mouse_activated PASS"
            "CHECK: gui_mouse_command PASS"
            "CHECK: gui_mouse_captured PASS"
            "CHECK: gui_mouse_released_off PASS"
            "CHECK: gui_mouse_shift PASS"
            "CHECK: gui_mouse_through PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The keyboard calls COMCTL32 needs, with Q43USER's answers: Shift held and
    # let go, the state set and put back, the layout, the codes and the names.
    forever95_build_pe_fixture(
        NAME app_gui_keyboard
        SOURCE app_gui_keyboard.c
        DEF kernel32_gui_keyboard.def
        LIBRARIES user32_keyboard.def
        PROFILE minimal
        OUT_VARIABLE gui_keyboard_fixture)

    forever95_add_qemu_test(
        NAME gui.keyboard
        ALSO_CPU 486
        APP "${gui_keyboard_fixture}"
        LABELS "gui;win32;input"
        EXPECT
            "TEST_BEGIN: gui.keyboard"
            "CHECK: gui_keyboard_held PASS"
            "CHECK: gui_keyboard_released PASS"
            "CHECK: gui_keyboard_set PASS"
            "CHECK: gui_keyboard_layout PASS"
            "CHECK: gui_keyboard_map PASS"
            "CHECK: gui_keyboard_names PASS"
            "CHECK: gui_keyboard_unwritable PASS"
            "CHECK: gui_keyboard_stack_balance PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # SendNotifyMessageA to the caller's own window and another thread's,
    # SetLastErrorEx, and TrackPopupMenu's answers (Q43USER).
    forever95_build_pe_fixture(
        NAME app_gui_notify
        SOURCE app_gui_notify.c
        DEF kernel32_gui_notify.def
        LIBRARIES user32_notify.def
        PROFILE minimal
        OUT_VARIABLE gui_notify_fixture)

    forever95_add_qemu_test(
        NAME gui.notify
        ALSO_CPU 486
        APP "${gui_notify_fixture}"
        LABELS "gui;win32;input"
        EXPECT
            "TEST_BEGIN: gui.notify"
            "CHECK: gui_notify_own PASS"
            "CHECK: gui_notify_other PASS"
            "CHECK: gui_notify_not_a_window PASS"
            "CHECK: gui_notify_last_error PASS"
            "CHECK: gui_notify_track_chosen PASS"
            "CHECK: gui_notify_track_cancelled PASS"
            "CHECK: gui_notify_track_returned PASS"
            "CHECK: gui_notify_stack_balance PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # DrawTextExA's tab length, margins and count drawn, with Q43USER's two
    # calls answered as Windows 95 answered them.
    forever95_build_pe_fixture(
        NAME app_gui_drawtextex
        SOURCE app_gui_drawtextex.c
        DEF kernel32_gui_keyboard.def
        LIBRARIES user32_drawtextex.def
        PROFILE minimal
        OUT_VARIABLE gui_drawtextex_fixture)

    forever95_add_qemu_test(
        NAME gui.drawtextex
        ALSO_CPU 486
        APP "${gui_drawtextex_fixture}"
        LABELS "gui;win32;gfx"
        EXPECT
            "TEST_BEGIN: gui.drawtextex"
            "CHECK: gui_drawtextex_calc PASS"
            "CHECK: gui_drawtextex_draw PASS"
            "CHECK: gui_drawtextex_plain PASS"
            "CHECK: gui_drawtextex_unreadable PASS"
            "CHECK: gui_drawtextex_stack_balance PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The message filters: Q43USER's CallMsgFilterA with none and with one,
    # the chains, and what is refused; one filter is left for the reap.
    forever95_build_pe_fixture(
        NAME app_gui_hooks
        SOURCE app_gui_hooks.c
        DEF kernel32_gui_hooks.def
        LIBRARIES user32_hooks.def
        PROFILE minimal
        OUT_VARIABLE gui_hooks_fixture)

    forever95_add_qemu_test(
        NAME gui.hooks
        ALSO_CPU 486
        APP "${gui_hooks_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.hooks"
            "CHECK: gui_hooks_measured PASS"
            "CHECK: gui_hooks_chain PASS"
            "CHECK: gui_hooks_chain_end PASS"
            "CHECK: gui_hooks_system_first PASS"
            "CHECK: gui_hooks_refused PASS"
            "CHECK: gui_hooks_stack_balance PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # ADR-248: WH_CBT on the program's own thread, as MFC sets it: the hook
    # hears of a window before the window does, with its CREATESTRUCTA, may
    # subclass it there and may refuse it; it hears of DestroyWindow first and
    # may refuse that; activation, the focus, minimizing, a system command and
    # a move are each its to refuse; a chain; every thread needs a module.
    forever95_build_pe_fixture(
        NAME app_gui_cbt
        SOURCE app_gui_cbt.c
        DEF kernel32_gui_cbt.def
        LIBRARIES user32_gui_cbt.def
        PROFILE minimal
        OUT_VARIABLE gui_cbt_fixture)

    forever95_add_qemu_test(
        NAME gui.hooks_cbt
        ALSO_CPU 486
        APP "${gui_cbt_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.hooks_cbt"
            "CHECK: gui_cbt_create_first PASS"
            "CHECK: gui_cbt_create_struct PASS"
            "CHECK: gui_cbt_destroy PASS"
            "CHECK: gui_cbt_subclass PASS"
            "CHECK: gui_cbt_create_refused PASS"
            "CHECK: gui_cbt_destroy_refused PASS"
            "CHECK: gui_cbt_chain PASS"
            "CHECK: gui_cbt_every_thread PASS"
            "CHECK: gui_cbt_stack_balance PASS"
            "CHECK: gui_cbt_activate PASS"
            "CHECK: gui_cbt_focus PASS"
            "CHECK: gui_cbt_minmax PASS"
            "CHECK: gui_cbt_syscommand PASS"
            "CHECK: gui_cbt_movesize PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "K32_UNIMPLEMENTED:"
            "PANIC:"
            "USER_EXCEPTION:")

    # MFC's DLLs import these four for text and tables: CharLowerBuffA,
    # OemToCharA, GetTabbedTextExtentA and CopyAcceleratorTableA.
    forever95_build_pe_fixture(
        NAME app_gui_user_text
        SOURCE app_gui_user_text.c
        DEF kernel32_gui_user_text.def
        LIBRARIES user32_gui_user_text.def
        RESOURCES app_gui_user_text.rc
        PROFILE minimal
        OUT_VARIABLE gui_user_text_fixture)

    forever95_add_qemu_test(
        NAME gui.user_text
        APP "${gui_user_text_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.user_text"
            "CHECK: gui_utext_lower_buff PASS"
            "CHECK: gui_utext_oem_to_char PASS"
            "CHECK: gui_utext_tabbed_extent PASS"
            "CHECK: gui_utext_copy_table PASS"
            "CHECK: gui_utext_stack_balance PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # MFC's DLLs import these for queues and DDE: PostThreadMessageA to this
    # thread and another, WaitMessage, SetMessageQueue and ReuseDDElParam.
    forever95_build_pe_fixture(
        NAME app_gui_user_queue
        SOURCE app_gui_user_queue.c
        DEF kernel32_gui_user_queue.def
        LIBRARIES user32_gui_user_queue.def
        PROFILE minimal
        OUT_VARIABLE gui_user_queue_fixture)

    forever95_add_qemu_test(
        NAME gui.user_queue
        APP "${gui_user_queue_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.user_queue"
            "CHECK: gui_uqueue_post_thread PASS"
            "CHECK: gui_uqueue_wait_message PASS"
            "CHECK: gui_uqueue_set_queue PASS"
            "CHECK: gui_uqueue_dde_reuse PASS"
            "CHECK: gui_uqueue_stack_balance PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # MFC's DLLs import these for windows and the pointer: ShowOwnedPopups
    # and ClipCursor.
    forever95_build_pe_fixture(
        NAME app_gui_user_windows
        SOURCE app_gui_user_windows.c
        DEF kernel32_gui_user_windows.def
        LIBRARIES user32_gui_user_windows.def
        PROFILE minimal
        OUT_VARIABLE gui_user_windows_fixture)

    forever95_add_qemu_test(
        NAME gui.user_windows
        APP "${gui_user_windows_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.user_windows"
            "CHECK: gui_uwin_owned_popups PASS"
            "CHECK: gui_uwin_clip_cursor PASS"
            "CHECK: gui_uwin_stack_balance PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # ADR-250: palettes a program makes keep their entries, as Paint's colour
    # box needs, and PALETTEINDEX draws through the DC's palette.
    forever95_build_pe_fixture(
        NAME app_gui_palette
        SOURCE app_gui_palette.c
        DEF kernel32_gui_palette.def
        LIBRARIES user32_gui_palette.def gdi32_gui_palette.def
        PROFILE minimal
        OUT_VARIABLE gui_palette_fixture)

    forever95_add_qemu_test(
        NAME gui.palette
        APP "${gui_palette_fixture}"
        LABELS "gui;gfx;win32"
        EXPECT
            "TEST_BEGIN: gui.palette"
            "CHECK: gui_pal_create PASS"
            "CHECK: gui_pal_set PASS"
            "CHECK: gui_pal_resize PASS"
            "CHECK: gui_pal_nearest PASS"
            "CHECK: gui_pal_index_color PASS"
            "CHECK: gui_pal_stack_balance PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # ADR-250: the GDI32 calls Paint and MFC import that were missing, each
    # drawn into a memory DC and read back.
    forever95_build_pe_fixture(
        NAME app_gui_gdi_paint
        SOURCE app_gui_gdi_paint.c
        DEF kernel32_gui_gdi_paint.def
        LIBRARIES user32_gui_gdi_paint.def gdi32_gui_gdi_paint.def
        PROFILE minimal
        OUT_VARIABLE gui_gdi_paint_fixture)

    forever95_add_qemu_test(
        NAME gui.gdi_paint
        APP "${gui_gdi_paint_fixture}"
        LABELS "gui;gfx;win32"
        EXPECT
            "TEST_BEGIN: gui.gdi_paint"
            "CHECK: gui_gdip_stack_balance PASS"
            "CHECK: gui_gdip_dibitmap PASS"
            "CHECK: gui_gdip_dibitmap_mono PASS"
            "CHECK: gui_gdip_polyline PASS"
            "CHECK: gui_gdip_polyline_to PASS"
            "CHECK: gui_gdip_polyline_many PASS"
            "CHECK: gui_gdip_fill_mode PASS"
            "CHECK: gui_gdip_winding PASS"
            "CHECK: gui_gdip_polygon_region PASS"
            "CHECK: gui_gdip_ext_clip PASS"
            "CHECK: gui_gdip_round_rect PASS"
            "CHECK: gui_gdip_bezier PASS"
            "CHECK: gui_gdip_bezier_to PASS"
            "CHECK: gui_gdip_flood_surface PASS"
            "CHECK: gui_gdip_flood_border PASS"
            "CHECK: gui_gdip_stretch_in_place PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # ADR-250: GDI32's pens, arcs, state and font calls Paint and MFC import
    # that were missing: their answers and the pixels they leave.
    forever95_build_pe_fixture(
        NAME app_gui_gdi_state
        SOURCE app_gui_gdi_state.c
        DEF kernel32_gui_gdi_state.def
        LIBRARIES user32_gui_gdi_state.def gdi32_gui_gdi_state.def
        PROFILE minimal
        OUT_VARIABLE gui_gdi_state_fixture)

    forever95_add_qemu_test(
        NAME gui.gdi_state
        APP "${gui_gdi_state_fixture}"
        LABELS "gui;gfx;win32"
        TIMEOUT 30
        EXPECT
            "TEST_BEGIN: gui.gdi_state"
            "CHECK: gui_gdis_stack_balance PASS"
            "CHECK: gui_gdis_ext_pen PASS"
            "CHECK: gui_gdis_arc_direction PASS"
            "CHECK: gui_gdis_stubs PASS"
            "CHECK: gui_gdis_clip_path PASS"
            "CHECK: gui_gdis_mapping PASS"
            "CHECK: gui_gdis_char_extra PASS"
            "CHECK: gui_gdis_justification PASS"
            "CHECK: gui_gdis_mapper_escape PASS"
            "CHECK: gui_gdis_enum_fonts PASS"
            "CHECK: gui_gdis_fill_section PASS"
            "CHECK: gui_gdis_display_dc PASS"
            "CHECK: gui_gdis_dib_into_mono PASS"
            "CHECK: gui_gdis_fill_around PASS"
            "CHECK: gui_gdis_fill_comb PASS"
            "CHECK: gui_gdis_mono_rules PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # ADR-253: Paint's picture, a DIB section, kept in step with its bytes at
    # less cost: every drawing call's pixels in the bytes, compared whole with
    # a bitmap of the screen's depth; and a fixed run whose rows read and
    # written the test kernel counts.
    forever95_build_pe_fixture(
        NAME app_gui_section
        SOURCE app_gui_section.c
        DEF kernel32_gui_section.def
        LIBRARIES user32_gui_section.def gdi32_gui_section.def
        PROFILE minimal
        OUT_VARIABLE gui_section_fixture)

    forever95_add_qemu_test(
        NAME gui.section
        APP "${gui_section_fixture}"
        LABELS "gui;gfx;win32"
        TIMEOUT 60
        EXPECT
            "TEST_BEGIN: gui.section"
            "CHECK: gui_section_stack_balance PASS"
            "CHECK: gui_section_sweep PASS"
            "CHECK: gui_section_loop PASS"
            "CHECK: gui_section_after_draw PASS"
            "CHECK: gui_section_protect PASS"
            "CHECK: gui_section_gray PASS"
            "CHECK: gui_section_table0 PASS"
            "CHECK: gui_section_table_change PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # ADR-254: the desktop's wallpaper set as Paint sets it, from a bitmap file
    # the program writes to C:: tiled, centred, a missing file refused and the
    # wallpaper taken away, each change told and the path kept.
    forever95_build_pe_fixture(
        NAME app_gui_wallpaper
        SOURCE app_gui_wallpaper.c
        DEF kernel32_gui_wallpaper.def
        LIBRARIES advapi32_gui_wallpaper.def user32_gui_wallpaper.def gdi32_gui_wallpaper.def
        PROFILE minimal
        OUT_VARIABLE gui_wallpaper_fixture)
    get_property(wallpaper_disk GLOBAL PROPERTY FOREVER95_DISK_hand)

    forever95_add_qemu_test(
        NAME gui.wallpaper
        APP "${gui_wallpaper_fixture}"
        SYSTEM c_drive
        LIBRARIES "${wallpaper_disk}"
        LABELS "gui;win32;component"
        TIMEOUT 60
        EXPECT
            "TEST_BEGIN: gui.wallpaper"
            "COMPONENT: fat ready"
            "CHECK: gui_wall_tiled PASS"
            "CHECK: gui_wall_told PASS"
            "CHECK: gui_wall_kept PASS"
            "CHECK: gui_wall_centred PASS"
            "CHECK: gui_wall_missing PASS"
            "CHECK: gui_wall_removed PASS"
            "CHECK: gui_wall_painted PASS"
            "CHECK: gui_wall_clipped PASS"
            "CHECK: gui_wall_quiet PASS"
            "CHECK: gui_wall_ini PASS"
            "CHECK: gui_wall_absent_tiles PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # ADR-202, Q100DLGX: another process's dialog told through the dialog item
    # calls and SetWindowTextA, the texts only kept, the rest sent, and each
    # read back from here and from there.
    forever95_build_pe_fixture(
        NAME app_gui_items_across
        SOURCE app_gui_items_across.c
        DEF kernel32_gui_items_across.def
        LIBRARIES user32_gui_items_across.def
        PROFILE minimal
        OUT_VARIABLE gui_items_across_fixture)

    forever95_add_qemu_test(
        NAME gui.items_across
        APP "${gui_items_across_fixture}"
        LABELS "gui;win32"
        TIMEOUT 60
        EXPECT
            "TEST_BEGIN: gui.items_across"
            "CHECK: gui_items_text PASS"
            "CHECK: gui_items_check PASS"
            "CHECK: gui_items_send PASS"
            "CHECK: gui_items_title PASS"
            "CHECK: gui_items_closed PASS"
            "CHECK: gui_items_int PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    forever95_add_qemu_test(
        NAME gui.section_cost
        APP "${gui_section_fixture}"
        ARGS "/cost"
        LABELS "gui;gfx;win32"
        TIMEOUT 60
        EXPECT
            "TEST_BEGIN: gui.section_cost"
            "CHECK: gui_section_stack_balance PASS"
            "CHECK: gui_section_white PASS"
            "CHECK: gui_section_lines PASS"
            "CHECK: gui_section_set PASS"
            "CHECK: gui_section_seen PASS"
            "CHECK: gui_section_writes_drawn PASS"
            "CHECK: gui_section_reads_written PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # ADR-250: metafiles in memory, as MFC30 makes one when Paint copies: what
    # a metafile DC records, enumerated, played, copied and played record by
    # record.
    forever95_build_pe_fixture(
        NAME app_gui_metafile
        SOURCE app_gui_metafile.c
        DEF kernel32_gui_metafile.def
        LIBRARIES user32_gui_metafile.def gdi32_gui_metafile.def
        PROFILE minimal
        OUT_VARIABLE gui_metafile_fixture)

    forever95_add_qemu_test(
        NAME gui.metafile
        APP "${gui_metafile_fixture}"
        LABELS "gui;gfx;win32"
        EXPECT
            "TEST_BEGIN: gui.metafile"
            "CHECK: gui_meta_stack_balance PASS"
            "CHECK: gui_meta_recorded PASS"
            "CHECK: gui_meta_closed PASS"
            "CHECK: gui_meta_enumerated PASS"
            "CHECK: gui_meta_stopped PASS"
            "CHECK: gui_meta_played PASS"
            "CHECK: gui_meta_copied PASS"
            "CHECK: gui_meta_record PASS"
            "CHECK: gui_meta_dropped PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # What metafiles do not do yet is a trap until a program needs it
    # (ADR-026): a call a metafile DC does not record, and a metafile on disk.
    forever95_build_pe_fixture(
        NAME app_metafile_trap
        SOURCE app_metafile_trap.c
        DEF kernel32_metafile_trap.def
        LIBRARIES gdi32_metafile_trap.def
        PROFILE minimal
        OUT_VARIABLE metafile_trap_fixture)

    forever95_add_qemu_test(
        NAME gui.metafile_trap
        SUITE k32.exitprocess
        APP "${metafile_trap_fixture}"
        LABELS "gui;win32;negative"
        EXPECT_FAILURE
        EXPECT
            "APP: entered"
            "K32_UNIMPLEMENTED: LineTo on a metafile DC"
            "CHECK: exit_code FAIL"
        REJECT
            "TEST_RESULT: PASS"
            "APP_EXIT:")

    forever95_add_qemu_test(
        NAME gui.metafile_trap_file
        SUITE k32.exitprocess
        APP "${metafile_trap_fixture}"
        ARGS "/file"
        LABELS "gui;win32;negative"
        EXPECT_FAILURE
        EXPECT
            "APP: entered"
            "K32_UNIMPLEMENTED: CreateMetaFileA to a file"
            "CHECK: exit_code FAIL"
        REJECT
            "TEST_RESULT: PASS"
            "APP_EXIT:")

    forever95_add_qemu_test(
        NAME gui.metafile_trap_get
        SUITE k32.exitprocess
        APP "${metafile_trap_fixture}"
        ARGS "/get"
        LABELS "gui;win32;negative"
        EXPECT_FAILURE
        EXPECT
            "APP: entered"
            "K32_UNIMPLEMENTED: GetMetaFileA"
            "CHECK: exit_code FAIL"
        REJECT
            "TEST_RESULT: PASS"
            "APP_EXIT:")

    # MDI is not built: its three calls are traps until a program needs them
    # (ADR-026), here TranslateMDISysAccel.
    forever95_build_pe_fixture(
        NAME app_mdi_trap
        SOURCE app_mdi_trap.c
        LIBRARIES user32_mdi_trap.def
        PROFILE minimal
        OUT_VARIABLE mdi_trap_fixture)

    forever95_add_qemu_test(
        NAME gui.mdi_trap
        SUITE k32.exitprocess
        APP "${mdi_trap_fixture}"
        LABELS "gui;win32;negative"
        EXPECT_FAILURE
        EXPECT
            "APP: entered"
            "K32_UNIMPLEMENTED: TranslateMDISysAccel"
            "CHECK: exit_code FAIL"
        REJECT
            "TEST_RESULT: PASS"
            "APP_EXIT:")

    # A hook type that is not built ends the program that asks for it, as
    # ADR-026's traps do: it must never come back as if it had worked.
    forever95_build_pe_fixture(
        NAME app_hook_trap
        SOURCE app_hook_trap.c
        DEF kernel32_hook_trap.def
        LIBRARIES user32_hook_trap.def
        PROFILE minimal
        OUT_VARIABLE hook_trap_fixture)

    forever95_add_qemu_test(
        NAME gui.hook_trap
        SUITE k32.exitprocess
        APP "${hook_trap_fixture}"
        LABELS "gui;win32;negative"
        EXPECT_FAILURE
        EXPECT
            "APP: entered"
            "K32_UNIMPLEMENTED: SetWindowsHookExA WH_KEYBOARD"
            "CHECK: exit_code FAIL"
        REJECT
            "TEST_RESULT: PASS"
            "APP_EXIT:")

    # GrayStringA: Q43USER's calls answered and drawn as Windows 95 did, a
    # black brush showing the grey, and a procedure's answer.
    forever95_build_pe_fixture(
        NAME app_gui_gray
        SOURCE app_gui_gray.c
        DEF kernel32_gui.def
        LIBRARIES user32_gray.def gdi32_gray.def
        PROFILE minimal
        OUT_VARIABLE gui_gray_fixture)

    forever95_add_qemu_test(
        NAME gui.gray
        ALSO_CPU 486
        APP "${gui_gray_fixture}"
        LABELS "gui;win32;gfx"
        EXPECT
            "TEST_BEGIN: gui.gray"
            "CHECK: gui_gray_measured PASS"
            "CHECK: gui_gray_brush PASS"
            "CHECK: gui_gray_answer PASS"
            "CHECK: gui_gray_stack_balance PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Showing and hiding as Q43USER measured: a static's answer to
    # WM_ERASEBKGND, ShowWindow's hide flags, and WM_SIZE at the first show.
    forever95_build_pe_fixture(
        NAME app_gui_hide_rules
        SOURCE app_gui_hide_rules.c
        DEF kernel32_gui.def
        LIBRARIES user32_hide_rules.def
        PROFILE minimal
        OUT_VARIABLE gui_hide_rules_fixture)

    forever95_add_qemu_test(
        NAME gui.hide_rules
        ALSO_CPU 486
        APP "${gui_hide_rules_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.hide_rules"
            "CHECK: gui_hide_static_erase PASS"
            "CHECK: gui_hide_flags PASS"
            "CHECK: gui_hide_size_once PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Arc, Polygon's refusals and SetObjectOwner, which COMCTL32 imports.
    forever95_build_pe_fixture(
        NAME app_gui_arc
        SOURCE app_gui_arc.c
        DEF kernel32_gui.def
        LIBRARIES user32_arc.def gdi32_arc.def
        PROFILE minimal
        OUT_VARIABLE gui_arc_fixture)

    forever95_add_qemu_test(
        NAME gui.arc
        ALSO_CPU 486
        APP "${gui_arc_fixture}"
        LABELS "gui;win32;gfx"
        EXPECT
            "TEST_BEGIN: gui.arc"
            "CHECK: gui_arc_upper_half PASS"
            "CHECK: gui_arc_polygon_refused PASS"
            "CHECK: gui_arc_owner PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The USER32 calls RICHED32 and WordPad import: the OEM buffers, the
    # message's extra information, UnregisterClassA, a window's words, ScrollDC
    # and the keyboard layouts.
    forever95_build_pe_fixture(
        NAME app_gui_wordpad_user
        SOURCE app_gui_wordpad_user.c
        DEF kernel32_wordpad_user.def
        LIBRARIES user32_wordpad_user.def gdi32_wordpad_user.def
        PROFILE minimal
        OUT_VARIABLE gui_wordpad_user_fixture)

    forever95_add_qemu_test(
        NAME gui.wordpad_user
        ALSO_CPU 486
        APP "${gui_wordpad_user_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.wordpad_user"
            "CHECK: gui_wordpad_user_oem PASS"
            "CHECK: gui_wordpad_user_extra PASS"
            "CHECK: gui_wordpad_user_unregister PASS"
            "CHECK: gui_wordpad_user_words PASS"
            "CHECK: gui_wordpad_user_scroll PASS"
            "CHECK: gui_wordpad_user_layouts PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The clipboard viewer chain Windows 95's OLEDLG joins in its Paste
    # Special box: joined, told of a change, left.
    forever95_build_pe_fixture(
        NAME app_gui_clip_viewer
        SOURCE app_gui_clip_viewer.c
        DEF kernel32_clip_viewer.def
        LIBRARIES user32_clip_viewer.def
        PROFILE minimal
        OUT_VARIABLE gui_clip_viewer_fixture)

    forever95_add_qemu_test(
        NAME gui.clip_viewer
        ALSO_CPU 486
        APP "${gui_clip_viewer_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.clip_viewer"
            "CHECK: gui_clip_viewer_joined PASS"
            "CHECK: gui_clip_viewer_changed PASS"
            "CHECK: gui_clip_viewer_left PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The GDI32 calls RICHED32 imports: InvertRgn, a metafile's bits out and in,
    # TrueType's measures on a raster face, TranslateCharsetInfo, UpdateColors;
    # and the inverted opaque rectangles that programs of MFC 3.0 ask for.
    forever95_build_pe_fixture(
        NAME app_gui_wordpad_gdi
        SOURCE app_gui_wordpad_gdi.c
        DEF kernel32_wordpad_gdi.def
        LIBRARIES user32_wordpad_gdi.def gdi32_wordpad_gdi.def
        PROFILE minimal
        OUT_VARIABLE gui_wordpad_gdi_fixture)

    forever95_add_qemu_test(
        NAME gui.wordpad_gdi
        ALSO_CPU 486
        APP "${gui_wordpad_gdi_fixture}"
        LABELS "gui;win32;gfx"
        EXPECT
            "TEST_BEGIN: gui.wordpad_gdi"
            "CHECK: gui_wordpad_gdi_invert PASS"
            "CHECK: gui_wordpad_gdi_bits PASS"
            "CHECK: gui_wordpad_gdi_measures PASS"
            "CHECK: gui_wordpad_gdi_charsets PASS"
            "CHECK: gui_wordpad_gdi_update PASS"
            "CHECK: gui_wordpad_gdi_ordered PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Who draws an owner-drawn combo box's field: the owner a drop-down list's,
    # the edit a drop-down's (WordPad's font box), the owner both lists' rows.
    forever95_build_pe_fixture(
        NAME app_gui_combo_owner
        SOURCE app_gui_combo_owner.c
        DEF kernel32_combo_owner.def
        LIBRARIES user32_combo_owner.def
        PROFILE minimal
        OUT_VARIABLE gui_combo_owner_fixture)

    forever95_add_qemu_test(
        NAME gui.combo_owner
        ALSO_CPU 486
        APP "${gui_combo_owner_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.combo_owner"
            "CHECK: gui_combo_owner_list_field PASS"
            "CHECK: gui_combo_owner_edit_field PASS"
            "CHECK: gui_combo_owner_rows PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A single-line edit selected by keys: Shift with End, the arrows and Home
    # extends the selection from its anchor, an arrow alone ends at its edge,
    # and a letter typed replaces it.
    forever95_build_pe_fixture(
        NAME app_gui_edit_select
        SOURCE app_gui_edit_select.c
        DEF kernel32_edit_select.def
        LIBRARIES user32_edit_select.def gdi32_edit_select.def
        PROFILE minimal
        OUT_VARIABLE gui_edit_select_fixture)

    forever95_add_qemu_test(
        NAME gui.edit_select
        ALSO_CPU 486
        APP "${gui_edit_select_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.edit_select"
            "CHECK: gui_edit_select_end PASS"
            "CHECK: gui_edit_select_left PASS"
            "CHECK: gui_edit_select_collapse PASS"
            "CHECK: gui_edit_select_home PASS"
            "CHECK: gui_edit_select_replace PASS"
            "CHECK: gui_edit_select_word PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A list box's tab stops: LBS_USETABSTOPS draws what follows a tab at the
    # next stop, LB_SETTABSTOPS sets them; Windows 95's OLEDLG hides a CLSID
    # column with one past the edge.
    forever95_build_pe_fixture(
        NAME app_gui_listbox_tabs
        SOURCE app_gui_listbox_tabs.c
        DEF kernel32_listbox_tabs.def
        LIBRARIES user32_listbox_tabs.def gdi32_listbox_tabs.def
        PROFILE minimal
        OUT_VARIABLE gui_listbox_tabs_fixture)

    forever95_add_qemu_test(
        NAME gui.listbox_tabs
        ALSO_CPU 486
        APP "${gui_listbox_tabs_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.listbox_tabs"
            "CHECK: gui_listbox_tabs_default PASS"
            "CHECK: gui_listbox_tabs_set PASS"
            "CHECK: gui_listbox_tabs_past PASS"
            "CHECK: gui_listbox_tabs_plain PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Text on a metafile DC as RichEdit draws WordPad's selection into the
    # picture MFC copies (ADR-257): the DC's answers, the records, their objects'
    # slots, and the text played back the same as drawn straight.
    forever95_build_pe_fixture(
        NAME app_gui_metafile_text
        SOURCE app_gui_metafile_text.c
        DEF kernel32_metafile_text.def
        LIBRARIES user32_metafile_text.def gdi32_metafile_text.def
        PROFILE minimal
        OUT_VARIABLE gui_metafile_text_fixture)

    forever95_add_qemu_test(
        NAME gui.metafile_text
        ALSO_CPU 486
        APP "${gui_metafile_text_fixture}"
        LABELS "gui;win32;gfx"
        EXPECT
            "TEST_BEGIN: gui.metafile_text"
            "CHECK: gui_meta_text_records PASS"
            "CHECK: gui_meta_text_slots PASS"
            "CHECK: gui_meta_text_played PASS"
            "CHECK: gui_meta_text_enumerated PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "K32_UNIMPLEMENTED:"
            "PANIC:"
            "USER_EXCEPTION:")

    # The window system's own loops hand what they take to a message filter:
    # a popup menu's, a message box's, a keyboard move's and IsDialogMessageA's.
    forever95_build_pe_fixture(
        NAME app_gui_loop_filters
        SOURCE app_gui_loop_filters.c
        DEF kernel32_loop_filters.def
        LIBRARIES user32_loop_filters.def
        PROFILE minimal
        OUT_VARIABLE gui_loop_filters_fixture)

    forever95_add_qemu_test(
        NAME gui.loop_filters
        ALSO_CPU 486
        APP "${gui_loop_filters_fixture}"
        LABELS "gui;win32;input"
        EXPECT
            "TEST_BEGIN: gui.loop_filters"
            "CHECK: gui_loops_menu PASS"
            "CHECK: gui_loops_message_box PASS"
            "CHECK: gui_loops_move PASS"
            "CHECK: gui_loops_dialog PASS"
            "CHECK: gui_loops_unhooked PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A message box told WM_INITDIALOG as a dialog is, hidden and with its
    # owner disabled, so that a CBT hook's subclass may centre it as MFC
    # centres Paint's and WordPad's boxes (run 12's SHOTSPA, SHOTSWP); the
    # Color and Explorer-style Open boxes already showing after their own
    # WM_INITDIALOG, which MFC leaves where they are, the Font box not.
    forever95_build_pe_fixture(
        NAME app_gui_box_init
        SOURCE app_gui_box_init.c
        DEF kernel32_gui_box_init.def
        LIBRARIES user32_gui_box_init.def comdlg32_gui_box_init.def gdi32_gui_box_init.def
        PROFILE minimal
        OUT_VARIABLE gui_box_init_fixture)

    forever95_add_qemu_test(
        NAME gui.box_init
        APP "${gui_box_init_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.box_init"
            "CHECK: gui_box_init_told PASS"
            "CHECK: gui_box_init_owner PASS"
            "CHECK: gui_box_init_centred PASS"
            "CHECK: gui_box_init_answered PASS"
            "CHECK: gui_box_init_color_shown PASS"
            "CHECK: gui_box_init_open_shown PASS"
            "CHECK: gui_box_init_font_hidden PASS"
            "CHECK: gui_box_init_color_opened PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # What Windows 95's 4.70 common controls ask of the window system, as
    # Q48CCA saw it answered: the form of their notices, the messages that
    # tell a window its style changes, properties found by atom, the frames
    # and placements their creation and going bring, the static edge, a
    # grip's corner that sizes its window, and the pointer moved again when
    # the window it was last over goes.
    forever95_build_pe_fixture(
        NAME app_gui_control_messages
        SOURCE app_gui_control_messages.c
        DEF kernel32_control_messages.def
        LIBRARIES user32_control_messages.def gdi32_control_messages.def
        PROFILE minimal
        OUT_VARIABLE gui_control_messages_fixture)

    forever95_add_qemu_test(
        NAME gui.control_messages
        ALSO_CPU 486
        APP "${gui_control_messages_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.control_messages"
            "CHECK: gui_ctlmsg_format_query PASS"
            "CHECK: gui_ctlmsg_format_other PASS"
            "CHECK: gui_ctlmsg_style_in_create PASS"
            "CHECK: gui_ctlmsg_style_window PASS"
            "CHECK: gui_ctlmsg_style_rewritten PASS"
            "CHECK: gui_ctlmsg_other_longs PASS"
            "CHECK: gui_ctlmsg_prop_atoms PASS"
            "CHECK: gui_ctlmsg_prop_references PASS"
            "CHECK: gui_ctlmsg_nccreate_frame PASS"
            "CHECK: gui_ctlmsg_create_move PASS"
            "CHECK: gui_ctlmsg_destroy_hidden PASS"
            "CHECK: gui_ctlmsg_child_activate PASS"
            "CHECK: gui_ctlmsg_static_edge PASS"
            "CHECK: gui_ctlmsg_corner_routed PASS"
            "CHECK: gui_ctlmsg_destroy_moves PASS"
            "CHECK: gui_ctlmsg_stack_balance PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # What a window that clips its children, and the children, are told of
    # their frames and backgrounds inside the calls that place and destroy
    # them, in Windows 95's order (Q48CCA's controls and their parent).
    forever95_build_pe_fixture(
        NAME app_gui_clip_paint
        SOURCE app_gui_clip_paint.c
        DEF kernel32_gui.def
        LIBRARIES user32_clip_paint.def
        PROFILE minimal
        OUT_VARIABLE gui_clip_paint_fixture)

    forever95_add_qemu_test(
        NAME gui.clip_paint
        ALSO_CPU 486
        APP "${gui_clip_paint_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.clip_paint"
            "CHECK: gui_clip_moved PASS"
            "CHECK: gui_clip_grown PASS"
            "CHECK: gui_clip_shrunk PASS"
            "CHECK: gui_clip_never_painted PASS"
            "CHECK: gui_clip_uncovered PASS"
            "CHECK: gui_clip_owed_under PASS"
            "CHECK: gui_clip_sibling PASS"
            "CHECK: gui_clip_order PASS"
            "CHECK: gui_clip_shown PASS"
            "CHECK: gui_clip_shown_inactive PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A window another process gives the foreground back to, as its own active
    # window goes, is raised over that process's other window and repainted
    # where it lay under it.
    forever95_build_pe_fixture(
        NAME app_gui_raise_across
        SOURCE app_gui_raise_across.c
        DEF kernel32_gui_raise_across.def
        LIBRARIES user32_gui_raise_across.def gdi32_gui_raise_across.def
        PROFILE minimal
        OUT_VARIABLE gui_raise_across_fixture)

    forever95_add_qemu_test(
        NAME gui.raise_across
        APP "${gui_raise_across_fixture}"
        LABELS "gui;win32"
        TIMEOUT 60
        EXPECT
            "TEST_BEGIN: gui.raise_across"
            "CHECK: gui_raise_active PASS"
            "CHECK: gui_raise_repainted PASS"
            "CHECK: gui_raise_ended PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A control bar hidden and shown again as MFC's RecalcLayout does it, its
    # dock given its height back as the tool dock beside gives back the room
    # it took: the bar is painted whole where the tool dock had been too.
    forever95_build_pe_fixture(
        NAME app_gui_bar_shown
        SOURCE app_gui_bar_shown.c
        DEF kernel32_gui.def
        LIBRARIES user32_bar_shown.def gdi32_bar_shown.def
        PROFILE minimal
        OUT_VARIABLE gui_bar_shown_fixture)

    forever95_add_qemu_test(
        NAME gui.bar_shown
        ALSO_CPU 486
        APP "${gui_bar_shown_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.bar_shown"
            "CHECK: gui_bar_first PASS"
            "CHECK: gui_bar_shown PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # An edit whose parent answers WM_CTLCOLOREDIT with the hollow brush fills
    # nothing, single-line and multi-line, and still writes its text.
    forever95_build_pe_fixture(
        NAME app_gui_edit_hollow
        SOURCE app_gui_edit_hollow.c
        DEF kernel32_gui.def
        LIBRARIES user32_edit_hollow.def gdi32_edit_hollow.def
        PROFILE minimal
        OUT_VARIABLE gui_edit_hollow_fixture)

    forever95_add_qemu_test(
        NAME gui.edit_hollow
        ALSO_CPU 486
        APP "${gui_edit_hollow_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.edit_hollow"
            "CHECK: gui_hollow_single PASS"
            "CHECK: gui_hollow_multi PASS"
            "CHECK: gui_hollow_brush PASS"
            "CHECK: gui_hollow_printed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A box laid out as our Save As box, over a red window: its face round a
    # dozen controls is painted whole, the gaps between them included.
    forever95_build_pe_fixture(
        NAME app_gui_box_face
        SOURCE app_gui_box_face.c
        DEF kernel32_gui.def
        LIBRARIES user32_box_face.def gdi32_box_face.def
        PROFILE minimal
        OUT_VARIABLE gui_box_face_fixture)

    forever95_add_qemu_test(
        NAME gui.box_face
        ALSO_CPU 486
        APP "${gui_box_face_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.box_face"
            "CHECK: gui_box_face_ended PASS"
            "CHECK: gui_box_face_gap PASS"
            "CHECK: gui_box_face_right PASS"
            "CHECK: gui_box_face_left PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A popup menu's loop hands the program its timers while it runs, and a
    # timer chooses an item with the keyboard from inside TrackPopupMenu; a
    # window invalidated from WM_ENTERIDLE is painted while the menu stays
    # open, as MFC's status bar is.
    forever95_build_pe_fixture(
        NAME app_gui_menu_timers
        SOURCE app_gui_menu_timers.c
        DEF kernel32_menu_timers.def
        LIBRARIES user32_menu_timers.def gdi32_menu_timers.def
        PROFILE minimal
        OUT_VARIABLE gui_menu_timers_fixture)

    forever95_add_qemu_test(
        NAME gui.menu_timers
        ALSO_CPU 486
        APP "${gui_menu_timers_fixture}"
        LABELS "gui;win32;input"
        EXPECT
            "TEST_BEGIN: gui.menu_timers"
            "CHECK: gui_menu_timers_inside PASS"
            "CHECK: gui_menu_timers_idle PASS"
            "CHECK: gui_menu_timers_stack_balance PASS"
            "CHECK: gui_menu_timers_idle_paint PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A property sheet's change of page as MFC 3.0's sheet makes it (WordPad's
    # Options box): the next page shown and drawn at a place of its own, then
    # moved where the page before it was, which its sheet still owes a paint.
    forever95_build_pe_fixture(
        NAME app_gui_pages
        SOURCE app_gui_pages.c
        DEF kernel32_pages.def
        LIBRARIES user32_pages.def gdi32_pages.def
        PROFILE minimal
        OUT_VARIABLE gui_pages_fixture)

    forever95_add_qemu_test(
        NAME gui.pages
        APP "${gui_pages_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.pages"
            "CHECK: pages_control PASS"
            "CHECK: pages_face PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Solid brushes on a monochrome bitmap, dithered as Windows 95 realizes
    # them there (Paint's black-and-white colour box, run 12's PA35;
    # Q100GSHP's red): FillRect, PatBlt and a rectangle's inside.
    forever95_build_pe_fixture(
        NAME app_gui_mono_brush
        SOURCE app_gui_mono_brush.c
        DEF kernel32_mono_brush.def
        LIBRARIES user32_mono_brush.def gdi32_mono_brush.def
        PROFILE minimal
        OUT_VARIABLE gui_mono_brush_fixture)

    forever95_add_qemu_test(
        NAME gui.mono_brush
        APP "${gui_mono_brush_fixture}"
        LABELS "gui;gfx;win32"
        EXPECT
            "TEST_BEGIN: gui.mono_brush"
            "CHECK: mono_brush_levels PASS"
            "CHECK: mono_brush_fill_rect PASS"
            "CHECK: mono_brush_patblt PASS"
            "CHECK: mono_brush_shape PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A window that does not clip its children, of a class drawn whole when its
    # size changes, sized with its corner kept by its own thread and by another:
    # a child its WM_SIZE leaves in place shows again after (Paint's tool box,
    # after SHOTS sized Paint's frame).
    forever95_build_pe_fixture(
        NAME app_gui_resize_children
        SOURCE app_gui_resize_children.c
        DEF kernel32_resize_children.def
        LIBRARIES user32_resize_children.def gdi32_resize_children.def
        PROFILE minimal
        OUT_VARIABLE gui_resize_children_fixture)

    forever95_add_qemu_test(
        NAME gui.resize_children
        APP "${gui_resize_children_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: gui.resize_children"
            "CHECK: resize_children_own PASS"
            "CHECK: resize_children_other PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Extended menus as Windows 95 reads them (Q82MEX): a MENUEX template in
    # the program's memory, and what GetMenuItemInfoA answers of its items.
    forever95_build_pe_fixture(
        NAME app_user_menuex
        SOURCE app_user_menuex.c
        DEF kernel32_menuex.def
        LIBRARIES user32_menuex.def
        PROFILE minimal
        OUT_VARIABLE user_menuex_fixture)

    forever95_add_qemu_test(
        NAME user.menuex
        ALSO_CPU 486
        APP "${user_menuex_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: user.menuex"
            "CHECK: user_menuex_loads PASS"
            "CHECK: user_menuex_items PASS"
            "CHECK: user_menuex_cut PASS"
            "CHECK: user_menuex_by_command PASS"
            "CHECK: user_menuex_refused PASS"
            "CHECK: user_menuex_help_ids PASS"
            "CHECK: user_menuex_insert PASS"
            "CHECK: user_menuex_set PASS"
            "CHECK: user_menuex_default PASS"
            "CHECK: user_menuex_radio PASS"
            "CHECK: user_menuex_marks PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The windows menus open in, Windows 95's class #32768 (Q82MENU lv2): the
    # system's one, hidden between menus, and one made for a popup menu alone.
    forever95_build_pe_fixture(
        NAME app_user_menu_levels
        SOURCE app_user_menu_levels.c
        DEF kernel32_menu_levels.def
        LIBRARIES user32_menu_levels.def
        PROFILE minimal
        OUT_VARIABLE user_menu_levels_fixture)

    forever95_add_qemu_test(
        NAME user.menu_levels
        ALSO_CPU 486
        APP "${user_menu_levels_fixture}"
        LABELS "gui;win32;input"
        EXPECT
            "TEST_BEGIN: user.menu_levels"
            "CHECK: user_menu_levels_system PASS"
            "CHECK: user_menu_levels_bar PASS"
            "CHECK: user_menu_levels_back PASS"
            "CHECK: user_menu_levels_alone PASS"
            "CHECK: user_menu_levels_gone PASS"
            "CHECK: user_menu_levels_rects PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Menus by level (Q82MENU): opened and closed by keys and by the mouse,
    # each level beside its parent in a window of its own.
    forever95_build_pe_fixture(
        NAME app_user_menu_cascade
        SOURCE app_user_menu_cascade.c
        DEF kernel32_menu_cascade.def
        LIBRARIES user32_menu_cascade.def
        PROFILE minimal
        OUT_VARIABLE user_menu_cascade_fixture)

    forever95_add_qemu_test(
        NAME user.menu_cascade
        ALSO_CPU 486
        APP "${user_menu_cascade_fixture}"
        LABELS "gui;win32;input"
        EXPECT
            "TEST_BEGIN: user.menu_cascade"
            "CHECK: user_menu_cascade_keys_open PASS"
            "CHECK: user_menu_cascade_keys_back PASS"
            "CHECK: user_menu_cascade_keys_choose PASS"
            "CHECK: user_menu_cascade_mouse_open PASS"
            "CHECK: user_menu_cascade_mouse_choose PASS"
            "CHECK: user_menu_cascade_hover PASS"
            "CHECK: user_menu_cascade_params PASS"
            "CHECK: user_menu_cascade_keyed_hover PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A send from another thread is answered inside a menu's loop and the
    # keyboard move's, as Windows 95 answers it (run 9's answers, part C).
    forever95_build_pe_fixture(
        NAME app_user_menu_sends
        SOURCE app_user_menu_sends.c
        DEF kernel32_menu_sends.def
        LIBRARIES user32_menu_sends.def
        PROFILE minimal
        OUT_VARIABLE user_menu_sends_fixture)

    forever95_add_qemu_test(
        NAME user.menu_sends
        ALSO_CPU 486
        APP "${user_menu_sends_fixture}"
        LABELS "gui;win32;input"
        EXPECT
            "TEST_BEGIN: user.menu_sends"
            "CHECK: user_menu_sends_menu PASS"
            "CHECK: user_menu_sends_move PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Two processes' windows placed as Q09EXPOS's are, the lower one clicked
    # by the host where the upper one does not cover it.
    forever95_build_pe_fixture(
        NAME app_gui_click
        SOURCE app_gui_click.c
        DEF kernel32_gui_click.def
        LIBRARIES user32_click.def
        PROFILE minimal
        OUT_VARIABLE gui_click_fixture)

    forever95_add_qemu_test(
        NAME gui.click_activate
        DIRECT
        ALSO_CPU 486
        APP "${gui_click_fixture}"
        ARGS "40 40 lower"
        NEXT_APP "${gui_click_fixture}"
        NEXT_ARGS "200 120 upper"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/click_lower.script"
        LABELS "gui;win32;input"
        EXPECT
            "TEST_BEGIN: gui.click_activate"
            "INPUT_READY:"
            "CHECK: click_programs_waited PASS"
            "CHECK: click_programs_waited_again PASS"
            "CHECK: click_close_requested PASS"
            "CHECK: click_programs_exited PASS"
            "CHECK: click_lower_activated PASS"
            "CHECK: click_lower_app_back PASS"
            "CHECK: click_lower_pressed PASS"
            "CHECK: click_lower_repainted PASS"
            "CHECK: click_lower_on_top PASS"
            "CHECK: click_upper_left_app PASS"
            "CHECK: click_upper_deactivated PASS"
            "CHECK: click_upper_below PASS"
            "GUI_FRAME_HASH: scene=click_activate fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_CLICK_ACTIVATE_SHA256}"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")
    forever95_add_qemu_test(
        NAME gui.click_activate_screendump
        APP "${gui_click_fixture}"
        ARGS "40 40 lower"
        NEXT_APP "${gui_click_fixture}"
        NEXT_ARGS "200 120 upper"
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/click_lower.script"
        SCREENDUMP "${FOREVER95_SCENE_CLICK_ACTIVATE_SHA256}"
        LABELS "gui;gfx;input"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_FRAME_READY: scene=click_activate"
            "CHECK: click_lower_activated PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # MVP-2: two processes' windows at once, placed where Q09EXPOS put its
    # two. The lower one waits; the upper one comes up over its corner and
    # closes itself, twice, the second time as a process launched while the
    # lower one lives. Scene C is both windows up, scene D the lower one
    # repainted after the first upper one went.
    forever95_build_pe_fixture(
        NAME app_gui_overlap
        SOURCE app_gui_overlap.c
        DEF kernel32_gui_overlap.def
        LIBRARIES user32_overlap.def gdi32_edges.def
        PROFILE minimal
        OUT_VARIABLE gui_overlap_fixture)

    set(mvp2_expect
        "CHECK: mvp2_upper_class PASS"
        "CHECK: mvp2_upper_painted PASS"
        "CHECK: mvp2_upper_found_other PASS"
        "CHECK: mvp2_upper_posted_other PASS"
        "CHECK: mvp2_upper_other_kept PASS"
        "CHECK: mvp2_upper_on_top PASS"
        "CHECK: mvp2_upper_invalidated_other PASS"
        "CHECK: mvp2_rounds PASS"
        "CHECK: mvp2_lower_waited PASS"
        "CHECK: mvp2_scenes PASS"
        "CHECK: mvp2_close_requested PASS"
        "CHECK: mvp2_lower_exited PASS"
        "CHECK: mvp2_lower_class PASS"
        "CHECK: mvp2_lower_painted PASS"
        "CHECK: mvp2_lower_repainted PASS"
        "CHECK: mvp2_lower_posts_arrived PASS"
        "CHECK: mvp2_lower_activation PASS"
        "CHECK: thread_frames PASS"
        "CHECK: gui_released PASS"
        "TEST_RESULT: PASS")
    set(mvp2_scenes
        "GUI_FRAME_HASH: scene=mvp2_c fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_MVP2_C_SHA256}"
        "GUI_FRAME_HASH: scene=mvp2_d fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_MVP2_D_SHA256}")
    set(mvp2_reject
        "APP: fault"
        "PANIC:"
        "USER_EXCEPTION:"
        "CHECK: mvp2_upper_class FAIL")

    forever95_add_qemu_test(
        NAME gui.mvp2
        DIRECT
        ALSO_CPU 486
        APP "${gui_overlap_fixture}"
        ARGS "40 40 hold 2"
        NEXT_APP "${gui_overlap_fixture}"
        NEXT_ARGS "200 120 close"
        LABELS "gui;gfx;process"
        EXPECT
            "GUI: desktop memfb 640x480"
            ${mvp2_scenes}
            ${mvp2_expect}
        REJECT ${mvp2_reject})

    # T7: CONSOLE.EXE serves the console the kernel starts it for; run as the
    # program, it serves none, and ends at once with no window.
    forever95_add_runtime_test(
        NAME runtime.console_alone
        APP "${FOREVER95_CONSOLE_PROGRAM}"
        LABELS "runtime;gui"
        EXPECT
            "APP: entered"
            "RUN: exited"
            "APP_EXIT: 1"
            "RUN: done"
        REJECT
            "RUN: waiting for input")

    # T7: a console program shown with CONSOLE.EXE in the boot. Its console
    # gets a window, drawn by another process but reported as the program's,
    # which takes a new title before SetConsoleTitleA returns, and which ends
    # with the program.
    forever95_build_pe_fixture(
        NAME app_console_view
        SOURCE app_console_view.c
        DEF kernel32_console_view.def
        LIBRARIES user32_console_view.def
        PROFILE minimal
        OUT_VARIABLE console_view_fixture)

    forever95_add_qemu_test(
        NAME console.view
        ALSO_CPU 486
        APP "${console_view_fixture}"
        CONSOLE_VIEW
        LABELS "win32;gui;process"
        EXPECT
            "TEST_BEGIN: console.view"
            "CHECK: view_window PASS"
            "CHECK: view_owner PASS"
            "CHECK: view_title PASS"
            "CHECK: view_retitled PASS"
            "CHECK: view_stack_balance PASS"
            "CHECK: view_ended PASS"
            "CHECK: processes_released PASS"
            "CHECK: objects_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # ADR-272: the same answers when the program's console has a window, and
    # each console AllocConsole makes, with CONSOLE.EXE in the boot.
    forever95_add_qemu_test(
        NAME console.origin_window
        APP "${FOREVER95_APP_CONSOLE_ORIGIN_FIXTURE}"
        ARGS window
        CONSOLE_VIEW
        LABELS "win32;gui;process"
        EXPECT
            "TEST_BEGIN: console.origin_window"
            "CHECK: origin_start PASS"
            "CHECK: origin_shared PASS"
            "CHECK: origin_own PASS"
            "CHECK: origin_detached PASS"
            "CHECK: origin_freed PASS"
            "CHECK: origin_allocated PASS"
            "CHECK: origin_stack_balance PASS"
            "CHECK: view_ended PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # ADR-272: a console program's console of its own, shown in a window of
    # its own as a windowed program starts one: its standard handles the
    # console's, what it writes mirrored, unless its starter gave it handles;
    # hidden when it was started hidden.
    forever95_build_pe_fixture(
        NAME app_console_child
        SOURCE app_console_child.c
        DEF kernel32_console_child.def
        LIBRARIES user32_console_child.def
        PROFILE minimal
        OUT_VARIABLE console_child_fixture)

    forever95_add_qemu_test(
        NAME console.child_shown
        ALSO_CPU 486
        APP "${console_child_fixture}"
        CONSOLE_VIEW
        TIMEOUT 60
        LABELS "win32;gui;process"
        EXPECT
            "TEST_BEGIN: console.child_shown"
            "APP_STDOUT: child_shown mirrored"
            "APP_STDOUT: child_shown kept"
            "CHECK: child_shown_window PASS"
            "CHECK: child_shown_kept PASS"
            "CHECK: child_shown_hidden PASS"
            "CHECK: child_shown_stack_balance PASS"
            "CHECK: view_ended PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP_STDOUT: child_shown unmirrored"
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # ADR-272: a console's window closed while its program runs. A program
    # with a control handler hears CTRL_CLOSE_EVENT; one without runs on, as
    # Windows 95's did (Q65RISK close_live).
    forever95_build_pe_fixture(
        NAME app_console_close
        SOURCE app_console_close.c
        DEF kernel32_console_close.def
        LIBRARIES user32_console_close.def
        PROFILE minimal
        OUT_VARIABLE console_close_fixture)

    forever95_add_qemu_test(
        NAME console.close
        APP "${console_close_fixture}"
        CONSOLE_VIEW
        TIMEOUT 60
        LABELS "win32;gui;process"
        EXPECT
            "TEST_BEGIN: console.close"
            "CHECK: console_close_heard PASS"
            "CHECK: console_close_runs_on PASS"
            "CHECK: console_close_stack_balance PASS"
            "CHECK: view_ended PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # A console's new title reaches a shell as a window's does: a taskbar's
    # listener is posted HSHELL_REDRAW for the console's window (Q84HOOK), so
    # that its button follows the title.
    forever95_build_pe_fixture(
        NAME app_console_redraw
        SOURCE app_console_redraw.c
        DEF kernel32_console_redraw.def
        LIBRARIES user32_console_redraw.def shell32_console_redraw.def
        PROFILE minimal
        OUT_VARIABLE console_redraw_fixture)

    forever95_add_qemu_test(
        NAME console.redraw
        APP "${console_redraw_fixture}"
        CONSOLE_VIEW
        TIMEOUT 60
        LABELS "win32;gui"
        EXPECT
            "TEST_BEGIN: console.redraw"
            "CHECK: console_redraw_told PASS"
            "CHECK: console_redraw_title PASS"
            "CHECK: console_redraw_stack_balance PASS"
            "CHECK: view_ended PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # T7: a windowed program that makes itself a console, as Q57CON does. The
    # console's window can be moved and brought to the front from the
    # program, and outlives FreeConsole while the program runs.
    forever95_build_pe_fixture(
        NAME app_console_window
        SOURCE app_console_window.c
        DEF kernel32_console_window.def
        LIBRARIES user32_console_window.def
        PROFILE minimal
        GUI
        OUT_VARIABLE console_window_fixture)

    forever95_add_qemu_test(
        NAME console.window
        ALSO_CPU 486
        APP "${console_window_fixture}"
        CONSOLE_VIEW
        LABELS "win32;gui;process"
        EXPECT
            "TEST_BEGIN: console.window"
            "CHECK: window_alloc PASS"
            "CHECK: window_found PASS"
            "CHECK: window_owner PASS"
            "CHECK: window_class PASS"
            "CHECK: window_placed PASS"
            "CHECK: window_foreground PASS"
            "CHECK: window_toolbar PASS"
            "CHECK: window_lingers PASS"
            "CHECK: window_stack_balance PASS"
            "CHECK: view_ended PASS"
            "CHECK: processes_released PASS"
            "CHECK: objects_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # T7: the console window drawn from its console: a line, every glyph,
    # each colour on each background, a box and the cursor, held while the
    # program waits to read.
    forever95_build_pe_fixture(
        NAME app_console_glyphs
        SOURCE app_console_glyphs.c
        DEF kernel32_console_glyphs.def
        PROFILE minimal
        OUT_VARIABLE console_glyphs_fixture)

    set(console_glyphs_expect
        "CHECK: console_waiting PASS"
        "CHECK: view_ended PASS"
        "CHECK: thread_frames PASS"
        "CHECK: objects_released PASS"
        "CHECK: gui_released PASS"
        "TEST_RESULT: PASS")
    set(console_glyphs_reject
        "APP: fault"
        "FAIL_REASON:"
        "PANIC:"
        "USER_EXCEPTION:")

    forever95_add_qemu_test(
        NAME console.glyphs
        DIRECT
        APP "${console_glyphs_fixture}"
        CONSOLE_VIEW
        LABELS "gui;gfx;win32"
        EXPECT
            "GUI_FRAME_HASH: scene=console_glyphs fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_CONSOLE_GLYPHS_SHA256}"
            ${console_glyphs_expect}
        REJECT ${console_glyphs_reject})

    # The same on the screen GRUB set up, where QEMU's own screenshot has to agree.
    forever95_add_qemu_test(
        NAME console.glyphs_screendump
        APP "${console_glyphs_fixture}"
        CONSOLE_VIEW
        SCREENDUMP "${FOREVER95_SCENE_CONSOLE_GLYPHS_SHA256}"
        LABELS "gui;gfx;win32"
        EXPECT
            "GUI: desktop multiboot-fb"
            ${console_glyphs_expect}
        REJECT ${console_glyphs_reject})

    # T7: keys typed into a console's window are its input: Q57CON's keys
    # make Q57CON's records, and, processed, Ctrl+C reaches the program as a
    # control event while the window, no client of the console, stays.
    forever95_build_pe_fixture(
        NAME app_console_keys
        SOURCE app_console_keys.c
        DEF kernel32_console_keys.def
        LIBRARIES user32_console_keys.def
        PROFILE minimal
        OUT_VARIABLE console_keys_fixture)

    set(console_keys_reject
        "APP: fault"
        "FAIL_REASON:"
        "PANIC:"
        "USER_EXCEPTION:")

    forever95_add_qemu_test(
        NAME console.keys
        DIRECT
        ALSO_CPU 486
        APP "${console_keys_fixture}"
        CONSOLE_VIEW
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/console_keys.script"
        LABELS "gui;input;win32"
        EXPECT
            "INPUT_READY:"
            "CHECK: console_waiting PASS"
            "CHECK: keys_program_exited PASS"
            "CHECK: keys_refused PASS"
            "CHECK: keys_records PASS"
            "CHECK: keys_stack_balance PASS"
            "CHECK: view_ended PASS"
            "CHECK: thread_frames PASS"
            "CHECK: objects_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT ${console_keys_reject})

    forever95_add_qemu_test(
        NAME console.keys_ctrl
        DIRECT
        APP "${console_keys_fixture}"
        ARGS "ctrl"
        CONSOLE_VIEW
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/console_keys.script"
        LABELS "gui;input;win32"
        EXPECT
            "INPUT_READY:"
            "CHECK: console_waiting PASS"
            "CHECK: keys_program_exited PASS"
            "CHECK: keys_refused PASS"
            "CHECK: keys_records PASS"
            "CHECK: keys_ctrl_event PASS"
            "CHECK: keys_view_kept PASS"
            "CHECK: keys_stack_balance PASS"
            "CHECK: view_ended PASS"
            "CHECK: thread_frames PASS"
            "CHECK: objects_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT ${console_keys_reject})

    # T7: a line typed into a console's window, edited and echoed as it is
    # typed (Q57CON's cooked phase); the window holds the echo while the
    # program waits to read again.
    forever95_build_pe_fixture(
        NAME app_console_typed
        SOURCE app_console_typed.c
        DEF kernel32_console_typed.def
        PROFILE minimal
        OUT_VARIABLE console_typed_fixture)

    set(console_typed_expect
        "INPUT_READY:"
        "APP_STDOUT: Type: Read: abd"
        "CHECK: console_waiting PASS"
        "CHECK: typed_waiting_again PASS"
        "CHECK: view_ended PASS"
        "CHECK: thread_frames PASS"
        "CHECK: objects_released PASS"
        "CHECK: gui_released PASS"
        "TEST_RESULT: PASS")

    forever95_add_qemu_test(
        NAME console.typed
        DIRECT
        APP "${console_typed_fixture}"
        CONSOLE_VIEW
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/console_typed.script"
        LABELS "gui;gfx;input;win32"
        EXPECT
            "GUI_FRAME_HASH: scene=console_typed fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_CONSOLE_TYPED_SHA256}"
            ${console_typed_expect}
        REJECT ${console_keys_reject})

    # The same on the screen GRUB set up, where QEMU's own screenshot has to agree.
    forever95_add_qemu_test(
        NAME console.typed_screendump
        APP "${console_typed_fixture}"
        CONSOLE_VIEW
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/console_typed.script"
        SCREENDUMP "${FOREVER95_SCENE_CONSOLE_TYPED_SHA256}"
        LABELS "gui;gfx;input;win32"
        EXPECT
            "GUI: desktop multiboot-fb"
            ${console_typed_expect}
        REJECT ${console_keys_reject})

    # T7: Alt+Space opens a console window's system menu, the window's own
    # items in it as K03 shows them, Edit with its submenu's arrow.
    set(console_menu_expect
        "INPUT_READY:"
        "CHECK: console_waiting PASS"
        "CHECK: menu_view_waiting PASS"
        "CHECK: menu_closed PASS"
        "CHECK: view_ended PASS"
        "CHECK: thread_frames PASS"
        "CHECK: objects_released PASS"
        "CHECK: gui_released PASS"
        "TEST_RESULT: PASS")

    forever95_add_qemu_test(
        NAME console.menu
        DIRECT
        APP "${console_glyphs_fixture}"
        CONSOLE_VIEW
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/console_menu.script"
        LABELS "gui;gfx;input;win32"
        EXPECT
            "GUI_FRAME_HASH: scene=console_menu fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_CONSOLE_MENU_SHA256}"
            ${console_menu_expect}
        REJECT ${console_keys_reject})

    # The same on the screen GRUB set up, where QEMU's own screenshot has to agree.
    forever95_add_qemu_test(
        NAME console.menu_screendump
        APP "${console_glyphs_fixture}"
        CONSOLE_VIEW
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/console_menu.script"
        SCREENDUMP "${FOREVER95_SCENE_CONSOLE_MENU_SHA256}"
        LABELS "gui;gfx;input;win32"
        EXPECT
            "GUI: desktop multiboot-fb"
            ${console_menu_expect}
        REJECT ${console_keys_reject})

    # T7: the runtime kernel shows a console program's console in a window
    # when the boot holds CONSOLE.EXE, and the run still ends with the
    # program, the window going with it.
    forever95_add_runtime_test(
        NAME runtime.console_hello
        APP "${FOREVER95_PLAIN_APP}"
        CONSOLE_VIEW
        LABELS "runtime;gui;historical"
        EXPECT
            "APP: entered"
            "APP_STDOUT: W95T|P12LERR|PASS"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # T8: init's console, in its window, shows the kernel log, and a console
    # program init starts shares it. INITSHOW finds the window shown, and
    # reads back the boot's first line and the line init logged as it started
    # it (ADR-174).
    set(init_show_program "${CMAKE_BINARY_DIR}/tests/init/INITSHOW.EXE")
    add_custom_command(
        OUTPUT "${init_show_program}"
        COMMAND ${CMAKE_COMMAND} -E copy "${FOREVER95_APP_INIT_SHOWN_FIXTURE}"
                "${init_show_program}"
        DEPENDS "${FOREVER95_APP_INIT_SHOWN_FIXTURE}"
        COMMENT "Naming the shown-console shell INITSHOW.EXE"
        VERBATIM)
    add_custom_target(init_show_program ALL DEPENDS "${init_show_program}")
    forever95_add_runtime_test(
        NAME runtime.init_shown
        INIT
        SHELL "${init_show_program}"
        CONSOLE_VIEW
        INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/shut_down.txt"
        LABELS "runtime;gui;process"
        TIMEOUT 30
        EXPECT
            "INIT: starting INITSHOW.EXE"
            "INIT: INITSHOW.EXE ended, exit code 0"
            "INIT: shutting down"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "APP_STDOUT: BOOT: entered"
            "APP: fault"
            "PANIC:")

    # T8b (ADR-183): with a window system, init asks about a drive it could
    # not mount in a dialog box over its console window, Retry, Continue or
    # Shut down, here answered by their keys: R fails again, C goes on, and
    # the shell finds C: not ready. The console's question never comes.
    forever95_add_runtime_test(
        NAME runtime.init_mount_dialog
        INIT
        SHELL "${FOREVER95_APP_INIT_DRIVE_FIXTURE}"
        SYSTEM c_drive
        CONSOLE_VIEW
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/init_mount_dialog.script"
        INPUT_READY "INIT: C: could not be mounted, error 21"
        LABELS "runtime;gui;input;component"
        TIMEOUT 40
        EXPECT
            "INIT: C: could not be mounted, error 21"
            "INIT: trying C: again"
            "INIT: going on without C:"
            "INIT: app_init_drive.exe ended, exit code 21"
            "INIT: shutting down"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "INIT: press R to try"
            "INIT: C: mounted"
            "APP: fault"
            "PANIC:")

    # A windowed shell that ends by itself, and the answer typed into init's
    # console window.
    forever95_add_runtime_test(
        NAME runtime.init_gui
        INIT
        SHELL "${FOREVER95_W95T_U02PAINT}"
        SHELL_ARGS "/auto"
        CONSOLE_VIEW
        INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/init_shut_down.script"
        INPUT_READY "INIT: press R to start U02PAINT.EXE again, S to shut down"
        LABELS "runtime;gui;historical;input"
        TIMEOUT 30
        EXPECT
            "INIT: starting U02PAINT.EXE"
            "INIT: U02PAINT.EXE ended, exit code 0"
            "INIT: shutting down"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "APP: fault"
            "PANIC:")

    # T7: console programs typed into through their console's window. Typed
    # input is echoed only onto the console, so each prints what Windows 95's
    # run of it printed from a file.
    function(forever95_add_console_typed_test name id sha256)
        forever95_historical_binary(program "w95tests/REF/OSR2/BIN/${id}.EXE" "${sha256}")
        file(READ "${CMAKE_SOURCE_DIR}/w95tests/REF/OSR2/RESULTS/AUTO/${id}.TXT" output)
        string(REGEX REPLACE "\n$" "" output "${output}")
        string(REPLACE "\n" ";" lines "${output}")
        set(exact "")
        foreach(line IN LISTS lines)
            string(APPEND exact "=${line}\n")
        endforeach()
        set(stdout_file "${CMAKE_BINARY_DIR}/tests/console/${name}.txt")
        file(WRITE "${stdout_file}" "${exact}")
        string(TOLOWER "${id}" script)
        forever95_add_runtime_test(
            NAME ${name}
            APP "${program}"
            CONSOLE_VIEW
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/console_${script}.script"
            INPUT_READY "RUN: waiting for input"
            STDOUT_EXACT "${stdout_file}"
            LABELS "runtime;gui;historical;input"
            EXPECT
                "RUN: waiting for input"
                "RUN: exited"
                "APP_EXIT: 0"
                "RUN: done")
    endfunction()

    forever95_add_console_typed_test(runtime.console_i01hello I01HELLO
        "70c2abb50b69b3bd7e6b3947b52cd16caa69926c49830a4db9d75e744fbf99c9")
    forever95_add_console_typed_test(runtime.console_i02echo I02ECHO
        "3d8f2278cb1e6b1dad6e4c0f2a19ab5584d83d89853d06e12f63d9ec62c0c24a")
    forever95_add_console_typed_test(runtime.console_i03upper I03UPPER
        "20e0bb3c95d91bfb8c36841f66e24cf77c85cecf4fdf1f98ba10682ec19bb3b7")

    # A console program for a person to type into, in its console's window.
    forever95_historical_binary(FOREVER95_W95T_I02ECHO_HAND "w95tests/REF/OSR2/BIN/I02ECHO.EXE"
        "3d8f2278cb1e6b1dad6e4c0f2a19ab5584d83d89853d06e12f63d9ec62c0c24a")
    forever95_add_hand_image(
        NAME hand.console
        APP "${FOREVER95_W95T_I02ECHO_HAND}"
        CONSOLE_VIEW)

    # T7: Q57CON makes itself a console, as a windowed program, and goes
    # through the console's calls, its window, its keys typed into the window
    # and a line typed to a reader thread. What differs from Windows 95 is
    # named: Program Manager is not here and the screen has 32 bits; the
    # module is C:\APP.EXE, so the first title is APP; there is no file
    # system to save the shots in, whose pixels the shots tests hold; and
    # IsWindow answers TRUE as 1, where Windows 95 gave a pointer.
    forever95_add_w95t_test(Q57CON
        "18be1c5539a11703140b5c46d71c7234096fa16b1157fca781e65fa8a5c45d79"
        CONSOLE_VIEW
        REPLACE
            "|bpp=24|" "|bpp=32|"
            "when=start|tray=0|pm=1|pmicon=0|fg=other" "when=start|tray=0|pm=0|pmicon=0|fg=none"
            "when=end|tray=0|pm=1|pmicon=0|fg=own" "when=end|tray=0|pm=0|pmicon=0|fg=own"
            "gettitle0|r=6|t=Q57CON" "gettitle0|r=3|t=APP"
            "|file=1|" "|file=0|"
            "|window=2178901372" "|window=1"
        MASK
            "(\\|shotw?\\|.*\\|crc=)0x[0-9A-F]+$" "\\1*"
        LABELS "gui"
        TIMEOUT 30)

    # Children's consoles and their windows (Q65RISK; ADR-272), held line for
    # line on the W95T disk with its console twin Q65CUI.EXE beside it: a
    # console program a windowed one starts gets a window titled after it,
    # gone when it ends; both flags are refused; a detached child makes a
    # console with AllocConsole; a running child whose window is closed runs
    # on; a child goes on writing to a console its parent has freed. Not ours
    # yet, so listed:
    # - the windows' places, down Windows 95's cascade where ours start at
    #   0,0 (masked; their size is the same);
    # - IsWindow's answer, a pointer of Windows 95's, as Q57CON's;
    # - the box Windows 95 shows at a refused close, and the window it then
    #   leaves until a second close;
    # - AllocConsole in a detached child left the last error 1 on Windows 95
    #   (one sample), 2 here;
    # - Windows 95 closed the window when its last client left after its
    #   owner had freed it; ours stays while its owner runs (ADR-171).
    forever95_add_w95t_test(Q65RISK
        "954e20538388f3778b934eeb5a010ba2f5f325f5bc5bd2192494f63c77997aa0"
        DISK w95t
        LIBRARIES Q65CUI.EXE "280b09f20c7d93a6b65f286d57021369fdade541d02437104086a63410275da2"
        CONSOLE_VIEW
        REPLACE
            "|close_after|child=0x00000102|window=2178901656" "|close_after|child=0x00000102|window=1"
            "|left|case=close_live|window=1|t=Q65 child|vis=1" "|left|case=close_live|window=0"
            "|alloc_child|done=1|r=1|err=1" "|alloc_child|done=1|r=1|err=2"
            "|free|r=1|err=0|window=2178900572" "|free|r=1|err=0|window=1"
            "|after_last|window=0" "|after_last|window=1"
        SKIP
            "\\|left_closed\\|"
            "\\|box\\|"
        MASK
            "(\\|newcon_r\\|).*$" "\\1*"
        LABELS "gui"
        TIMEOUT 120)

    # T7: a key typed with keybd_event reaches another thread's window while
    # the typist waits for something else, as Q57CON's keys reach its
    # console's window while it waits for its reader.
    forever95_build_pe_fixture(
        NAME app_gui_keybd_wake
        SOURCE app_gui_keybd_wake.c
        DEF kernel32_gui_keybd_wake.def
        LIBRARIES user32_gui_keybd_wake.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_keybd_wake_fixture)

    forever95_add_qemu_test(
        NAME gui.keybd_wake
        ALSO_CPU 486
        APP "${gui_keybd_wake_fixture}"
        LABELS "gui;input;thread"
        EXPECT
            "TEST_BEGIN: gui.keybd_wake"
            "CHECK: keybd_wake_reached PASS"
            "CHECK: keybd_wake_ended PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # A shell's work area: SPI_SETWORKAREA kept, and a window maximized into
    # what it leaves (ADR-185).
    forever95_build_pe_fixture(
        NAME app_gui_work_area
        SOURCE app_gui_work_area.c
        DEF kernel32_gui_work_area.def
        LIBRARIES user32_gui_work_area.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_work_area_fixture)

    forever95_add_qemu_test(
        NAME gui.work_area
        APP "${gui_work_area_fixture}"
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.work_area"
            "CHECK: work_area_screen PASS"
            "CHECK: work_area_set PASS"
            "CHECK: work_area_maximized PASS"
            "CHECK: work_area_cut PASS"
            "CHECK: work_area_whole PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # The topmost band: made, raised past, entered and left (ADR-187).
    forever95_build_pe_fixture(
        NAME app_gui_topmost
        SOURCE app_gui_topmost.c
        DEF kernel32_gui_topmost.def
        LIBRARIES user32_gui_topmost.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_topmost_fixture)

    forever95_add_qemu_test(
        NAME gui.topmost
        APP "${gui_topmost_fixture}"
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.topmost"
            "CHECK: topmost_create PASS"
            "CHECK: topmost_raise PASS"
            "CHECK: topmost_set PASS"
            "CHECK: topmost_owned PASS"
            "CHECK: topmost_long PASS"
            "CHECK: topmost_bottom PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # Minimizing and restoring as Q41MDIB traced it (mintop, restoretop), a
    # WM_QUERYOPEN that refuses, places side by side, and ARW_HIDE (ADR-188).
    forever95_build_pe_fixture(
        NAME app_gui_minimize
        SOURCE app_gui_minimize.c
        DEF kernel32_gui_minimize.def
        LIBRARIES user32_gui_minimize.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_minimize_fixture)

    forever95_add_qemu_test(
        NAME gui.minimize
        APP "${gui_minimize_fixture}"
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.minimize"
            "CHECK: minimize_order PASS"
            "CHECK: minimize_told PASS"
            "CHECK: minimize_state PASS"
            "CHECK: minimize_restore PASS"
            "CHECK: minimize_refused PASS"
            "CHECK: minimize_beside PASS"
            "CHECK: minimize_hidden PASS"
            "CHECK: minimize_uncovered PASS"
            "CHECK: minimize_next PASS"
            "CHECK: minimize_counted PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # Another program's icon taken from its file, SHELL.EXE's, as a shell
    # takes one (ADR-189).
    forever95_build_pe_fixture(
        NAME app_gui_extract_icon
        SOURCE app_gui_extract_icon.c
        DEF kernel32_gui_extract_icon.def
        LIBRARIES user32_gui_extract_icon.def gdi32_gui_extract_icon.def
                  shell32_extract_icon.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_extract_icon_fixture)

    forever95_add_qemu_test(
        NAME gui.extract_icon
        APP "${gui_extract_icon_fixture}"
        LIBRARIES "${FOREVER95_SHELL_PROGRAM}" "${CMAKE_SOURCE_DIR}/tests/disks/shell.txt"
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.extract_icon"
            "CHECK: extract_count PASS"
            "CHECK: extract_first PASS"
            "CHECK: extract_numbered PASS"
            "CHECK: extract_both PASS"
            "CHECK: extract_none PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # USER32, GDI32, SHELL32, COMDLG32 and ADVAPI32 imported by Windows 95's own
    # ordinals, as TASKMAN imports SHELL32's unnamed functions, and asked by
    # ordinal through GetProcAddress, aliases included (ADR-164).
    forever95_build_pe_fixture(
        NAME app_system_ordinals
        SOURCE app_system_ordinals.c
        DEF kernel32_system_ordinals.def
        LIBRARIES user32_ordinals.def gdi32_ordinals.def shell32_ordinals.def
                  comdlg32_ordinals.def advapi32_ordinals.def
        PROFILE minimal
        GUI
        OUT_VARIABLE system_ordinals_fixture)

    forever95_add_qemu_test(
        NAME dll.system_ordinals
        ALSO_CPU 486
        APP "${system_ordinals_fixture}"
        LABELS "gui;dll;pe"
        EXPECT
            "TEST_BEGIN: dll.system_ordinals"
            "CHECK: system_ordinals_bound PASS"
            "CHECK: system_ordinals_called PASS"
            "CHECK: system_ordinals_by_ordinal PASS"
            "CHECK: system_ordinals_misses PASS"
            "CHECK: system_ordinals_aliases PASS"
            "CHECK: system_ordinals_stack_balance PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # Messages to HWND_BROADCAST, as W2's Q102BCST measured Windows 95: every
    # top-level window, hidden, disabled and owned ones too, from the top of the
    # stacking order down, and no child; a post skips owned windows; each call
    # answers 1, and a send with a timeout writes 0 to its result.
    forever95_build_pe_fixture(
        NAME app_user_broadcast
        SOURCE app_user_broadcast.c
        DEF kernel32_user_broadcast.def
        LIBRARIES user32_user_broadcast.def
        PROFILE minimal
        GUI
        OUT_VARIABLE user_broadcast_fixture)

    forever95_add_qemu_test(
        NAME user.broadcast
        ALSO_CPU 486
        APP "${user_broadcast_fixture}"
        LABELS "gui;thread"
        EXPECT
            "TEST_BEGIN: user.broadcast"
            "CHECK: broadcast_send_all PASS"
            "CHECK: broadcast_send_order PASS"
            "CHECK: broadcast_send_answer PASS"
            "CHECK: broadcast_other_thread PASS"
            "CHECK: broadcast_post_owned PASS"
            "CHECK: broadcast_timeout PASS"
            "CHECK: broadcast_notify PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # Messages sent between a program's threads (ADR-202): answered on the
    # receiver's thread while the sender waits, within a time or not at all,
    # crossed sends both answered, SMTO_BLOCK, a receiver that ends, a
    # destroyed window.
    forever95_build_pe_fixture(
        NAME app_gui_send_threads
        SOURCE app_gui_send_threads.c
        DEF kernel32_gui_send_threads.def
        LIBRARIES user32_gui_send_threads.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_send_threads_fixture)

    forever95_add_qemu_test(
        NAME user.send_threads
        ALSO_CPU 486
        APP "${gui_send_threads_fixture}"
        LABELS "gui;thread"
        EXPECT
            "TEST_BEGIN: user.send_threads"
            "CHECK: send_idle PASS"
            "CHECK: send_timeout_idle PASS"
            "CHECK: send_null_result PASS"
            "CHECK: send_busy PASS"
            "CHECK: send_crossed PASS"
            "CHECK: send_block PASS"
            "CHECK: send_ended PASS"
            "CHECK: send_dead PASS"
            "CHECK: send_stack_balance PASS"
            "CHECK: send_nested PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # Sends to a thread waiting in MsgWaitForMultipleObjects for QS_SENDMESSAGE,
    # answered as they come, not at its next look a tick later; its event
    # still ends the wait.
    forever95_build_pe_fixture(
        NAME app_user_msgwait_send
        SOURCE app_user_msgwait_send.c
        DEF kernel32_user_msgwait_send.def
        LIBRARIES user32_user_msgwait_send.def
        PROFILE minimal
        GUI
        OUT_VARIABLE user_msgwait_send_fixture)

    forever95_add_qemu_test(
        NAME user.msgwait_send
        APP "${user_msgwait_send_fixture}"
        LABELS "gui;thread"
        EXPECT
            "TEST_BEGIN: user.msgwait_send"
            "CHECK: msgwait_send_at_once PASS"
            "CHECK: msgwait_send_event PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A thread's message queue and windows end with the thread while its
    # process goes on (ADR-226): seventy threads in turn, each with a window
    # and a message, past the sixty-four queues, where they ran out at the
    # sixteenth; a thread that ends with its window shown and active takes it
    # away, what it covered is repainted, a taskbar's listener is told, and
    # the window is no longer the active one.
    forever95_build_pe_fixture(
        NAME app_gui_thread_queues
        SOURCE app_gui_thread_queues.c
        DEF kernel32_gui_thread_queues.def
        LIBRARIES user32_gui_thread_queues.def shell32_gui_shell_hook.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_thread_queues_fixture)

    forever95_add_qemu_test(
        NAME user.thread_queues
        ALSO_CPU 486
        APP "${gui_thread_queues_fixture}"
        LABELS "gui;thread"
        EXPECT
            "TEST_BEGIN: user.thread_queues"
            "CHECK: thread_queues_in_turn PASS"
            "CHECK: thread_queues_left PASS"
            "CHECK: thread_queues_uncovered PASS"
            "CHECK: thread_queues_told PASS"
            "CHECK: thread_queues_active PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # FindWindowExA: top-level windows and a parent's children, by class name
    # or atom and by title, each found after the last, and nothing where
    # there is none.
    forever95_build_pe_fixture(
        NAME app_gui_find_window_ex
        SOURCE app_gui_find_window_ex.c
        DEF kernel32_gui_find_window_ex.def
        LIBRARIES user32_gui_find_window_ex.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_find_window_ex_fixture)

    forever95_add_qemu_test(
        NAME gui.find_window_ex
        APP "${gui_find_window_ex_fixture}"
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.find_window_ex"
            "CHECK: find_window_ex_top PASS"
            "CHECK: find_window_ex_children PASS"
            "CHECK: find_window_ex_none PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # Where CW_USEDEFAULT puts windows and MessageBoxA its box when a taskbar
    # leaves the others 640x452 (run 11's SHOTSV4, SHOTSV5, Q98SHLE): 480x321,
    # five places, the box centred on the work area; and as before on the whole
    # screen.
    forever95_build_pe_fixture(
        NAME app_gui_default_place
        SOURCE app_gui_default_place.c
        DEF kernel32_gui_default_place.def
        LIBRARIES user32_gui_default_place.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_default_place_fixture)

    forever95_add_qemu_test(
        NAME gui.default_place
        APP "${gui_default_place_fixture}"
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.default_place"
            "CHECK: default_place_places PASS"
            "CHECK: default_place_box PASS"
            "CHECK: default_place_dialog PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # A frame a window's WM_NCCALCSIZE keeps of its own, inside what its styles
    # take, as COMCTL32's toolbar keeps its divider (run 11's SHOTSW14): the
    # client a pop-up and a child are made with, moved and sized, and painted.
    forever95_build_pe_fixture(
        NAME app_gui_own_frame
        SOURCE app_gui_own_frame.c
        DEF kernel32_gui_own_frame.def
        LIBRARIES user32_gui_own_frame.def gdi32_gui_own_frame.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_own_frame_fixture)

    forever95_add_qemu_test(
        NAME gui.own_frame
        APP "${gui_own_frame_fixture}"
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.own_frame"
            "CHECK: own_frame_made PASS"
            "CHECK: own_frame_child PASS"
            "CHECK: own_frame_moved PASS"
            "CHECK: own_frame_painted PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # Saved bits a window under them made stale: one shown under the pop-up
    # that kept them, and one whose paint was owed as it kept them, are
    # painted again where it was; one that did not change gets its pixels back
    # and paints nothing (hand.shell: WinRAR's installer's last box over the
    # group window the shell made). A pop-up shown or hidden by SetWindowPos
    # keeps and gives back as ShowWindow's does; drawing through GetDC and a
    # window moved under it make the bits stale; one moved itself gives its
    # slot back; a window above it keeps its own pixels.
    forever95_build_pe_fixture(
        NAME app_gui_saved_bits_stale
        SOURCE app_gui_saved_bits_stale.c
        DEF kernel32_gui_saved_bits_stale.def
        LIBRARIES user32_gui_saved_bits_stale.def gdi32_gui_saved_bits_stale.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_saved_bits_stale_fixture)

    forever95_add_qemu_test(
        NAME gui.saved_bits_stale
        APP "${gui_saved_bits_stale_fixture}"
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.saved_bits_stale"
            "CHECK: saved_bits_stale_shown PASS"
            "CHECK: saved_bits_stale_owed PASS"
            "CHECK: saved_bits_stale_kept PASS"
            "CHECK: saved_bits_stale_painted PASS"
            "CHECK: saved_bits_stale_erased PASS"
            "CHECK: saved_bits_stale_frame PASS"
            "CHECK: saved_bits_stale_desktop PASS"
            "CHECK: saved_bits_stale_swp PASS"
            "CHECK: saved_bits_stale_swp_hide PASS"
            "CHECK: saved_bits_stale_getdc PASS"
            "CHECK: saved_bits_stale_moved PASS"
            "CHECK: saved_bits_stale_above PASS"
            "CHECK: saved_bits_stale_carried PASS"
            "CHECK: saved_bits_stale_reversed PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:"
        TIMEOUT 30)

    # Who takes the activation when the active window goes, as Q83ACT
    # measured it: the window active before it, and never the topmost tool
    # window above everything (ADR-215).
    forever95_build_pe_fixture(
        NAME app_gui_activation
        SOURCE app_gui_activation.c
        DEF kernel32_gui_activation.def
        LIBRARIES user32_gui_activation.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_activation_fixture)

    forever95_add_qemu_test(
        NAME gui.activation
        ALSO_CPU 486
        APP "${gui_activation_fixture}"
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.activation"
            "CHECK: activation_destroy PASS"
            "CHECK: activation_hide PASS"
            "CHECK: activation_minimize PASS"
            "CHECK: activation_disable PASS"
            "CHECK: activation_bottom PASS"
            "CHECK: activation_last PASS"
            "CHECK: activation_fallback PASS"
            "CHECK: activation_owner PASS"
            "CHECK: activation_owned PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # What a shell hears: RegisterShellHook's answers, and the "SHELLHOOK"
    # messages a listener is posted while minimized windows are hidden
    # (ADR-216); and its desktop, which a click activates where it is, under
    # every other window.
    forever95_build_pe_fixture(
        NAME app_gui_shell_hook
        SOURCE app_gui_shell_hook.c
        DEF kernel32_gui_shell_hook.def
        LIBRARIES user32_gui_shell_hook.def shell32_gui_shell_hook.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_shell_hook_fixture)

    forever95_add_qemu_test(
        NAME gui.shell_hook
        ALSO_CPU 486
        APP "${gui_shell_hook_fixture}"
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.shell_hook"
            "CHECK: shell_hook_answers PASS"
            "CHECK: shell_hook_quiet PASS"
            "CHECK: shell_hook_told PASS"
            "CHECK: shell_hook_silent PASS"
            "CHECK: shell_hook_forgotten PASS"
            "CHECK: shell_hook_under PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # ADR-284: window texts as long as Windows 95 keeps them (W2's Q102WTXT):
    # a static, a button and a top-level window keep 30,001 characters and
    # leave 40,000 and 70,000 empty; GetWindowTextA's count is a word; a full
    # text store leaves a text empty, and a window gone gives its room back.
    forever95_build_pe_fixture(
        NAME app_window_text
        SOURCE app_window_text.c
        DEF kernel32_window_text.def
        LIBRARIES user32_window_text.def
        PROFILE minimal
        GUI
        OUT_VARIABLE window_text_fixture)

    forever95_add_qemu_test(
        NAME user.window_text
        APP "${window_text_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: user.window_text"
            "CHECK: thread_exited PASS"
            "CHECK: window_text_static PASS"
            "CHECK: window_text_button PASS"
            "CHECK: window_text_top PASS"
            "CHECK: window_text_low_word PASS"
            "CHECK: window_text_store PASS"
            "CHECK: window_text_edit PASS"
            "CHECK: window_text_multiline PASS"
            "CHECK: window_text_edit_long PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # ADR-284: a dialog template's long texts, the Acrobat installer's lengths
    # and one past what a creation's payload holds, whole for the program and
    # for a WH_CBT hook; the longest goes through a global block, freed after.
    forever95_build_pe_fixture(
        NAME app_dialog_long_text
        SOURCE app_dialog_long_text.c
        DEF kernel32_dialog_long_text.def
        LIBRARIES user32_dialog_long_text.def
        PROFILE minimal
        GUI
        OUT_VARIABLE dialog_long_text_fixture)

    forever95_add_qemu_test(
        NAME user.dialog_long_text
        APP "${dialog_long_text_fixture}"
        LABELS "gui;win32"
        EXPECT
            "TEST_BEGIN: user.dialog_long_text"
            "CHECK: thread_exited PASS"
            "CHECK: dialog_long_texts PASS"
            "CHECK: dialog_long_past_payload PASS"
            "CHECK: dialog_long_hooked PASS"
            "CHECK: dialog_long_block_freed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # WM_COPYDATA from another process: the structure and its bytes reach the
    # window, and its answer comes back (ADR-217).
    forever95_build_pe_fixture(
        NAME app_user_copydata
        SOURCE app_user_copydata.c
        DEF kernel32_user_copydata.def
        LIBRARIES user32_user_copydata.def
        PROFILE minimal
        GUI
        OUT_VARIABLE user_copydata_fixture)

    forever95_add_qemu_test(
        NAME user.copydata
        ALSO_CPU 486
        APP "${user_copydata_fixture}"
        LABELS "gui;process"
        EXPECT
            "TEST_BEGIN: user.copydata"
            "CHECK: copydata_read PASS"
            "CHECK: copydata_answered PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # ADR-287: texts sent to another process's list box, combo box and
    # multi-line edit, and a broadcast WM_WININICHANGE's section, reach it as
    # texts; an owner-drawn list keeps its data; CB_GETLBTEXT comes back.
    forever95_build_pe_fixture(
        NAME app_carry_strings
        SOURCE app_carry_strings.c
        DEF kernel32_carry_strings.def
        LIBRARIES user32_carry_strings.def
        PROFILE minimal
        GUI
        OUT_VARIABLE carry_strings_fixture)

    forever95_add_qemu_test(
        NAME gui.carry_strings
        ALSO_CPU 486
        APP "${carry_strings_fixture}"
        LABELS "gui;process"
        EXPECT
            "TEST_BEGIN: gui.carry_strings"
            "CHECK: carry_list PASS"
            "CHECK: carry_data PASS"
            "CHECK: carry_combo PASS"
            "CHECK: carry_edit PASS"
            "CHECK: carry_section PASS"
            "CHECK: carry_answers PASS"
            "CHECK: carry_long PASS"
            "CHECK: carry_gave_up PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The views library's own checks (ADR-219): a program compiled with
    # programs/views as SHELL.EXE is, filling a folder's list and the
    # desktop's, which reads them with COMCTL32's messages.
    set(views_dir "${CMAKE_SOURCE_DIR}/programs/views")
    forever95_build_program(
        NAME VIEWSCHK.EXE
        DIRECTORY ../tests/fixtures/views
        SOURCES views_check.c ../../../programs/views/views.c ../../../programs/views/listview.c
                ../../../programs/views/header.c ../../../programs/views/tabs.c ../../../programs/views/tips.c
                ../../../programs/views/status.c ../../../programs/views/toolbar.c
                ../../../programs/views/icon_layout.c
        IMPORTS kernel32.def user32.def gdi32.def
        HEADERS "${views_dir}/views.h" "${views_dir}/icon_layout.h"
                "${CMAKE_SOURCE_DIR}/kernel/test/app_checks.h"
        OUT_VARIABLE views_check_program)

    forever95_add_qemu_test(
        NAME gui.views_scroll
        APP "${views_check_program}"
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.views_scroll"
            "CHECK: views_many PASS"
            "CHECK: views_rows PASS"
            "CHECK: views_bar PASS"
            "CHECK: views_visible PASS"
            "CHECK: views_desktop PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    forever95_add_qemu_test(
        NAME gui.views_modes
        APP "${views_check_program}"
        ARGS /modes
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.views_modes"
            "CHECK: views_small PASS"
            "CHECK: views_list PASS"
            "CHECK: views_back PASS"
            "CHECK: views_across PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    forever95_add_qemu_test(
        NAME gui.views_header
        APP "${views_check_program}"
        ARGS /header
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.views_header"
            "CHECK: views_header_layout PASS"
            "CHECK: views_header_items PASS"
            "CHECK: views_header_click PASS"
            "CHECK: views_header_drag PASS"
            "CHECK: views_header_fit PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    forever95_add_qemu_test(
        NAME gui.views_details
        APP "${views_check_program}"
        ARGS /details
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.views_details"
            "CHECK: views_details_rows PASS"
            "CHECK: views_details_width PASS"
            "CHECK: views_details_click PASS"
            "CHECK: views_details_fit PASS"
            "CHECK: views_details_sort PASS"
            "CHECK: views_details_band PASS"
            "CHECK: views_details_overhang PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    forever95_add_qemu_test(
        NAME gui.views_label
        APP "${views_check_program}"
        ARGS /label
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.views_label"
            "CHECK: views_label_begin PASS"
            "CHECK: views_label_wrap PASS"
            "CHECK: views_label_enter PASS"
            "CHECK: views_label_escape PASS"
            "CHECK: views_label_again PASS"
            "CHECK: views_label_kept PASS"
            "CHECK: views_label_emptied PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    forever95_add_qemu_test(
        NAME gui.views_select
        APP "${views_check_program}"
        ARGS /select
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.views_select"
            "CHECK: views_select_control PASS"
            "CHECK: views_select_band PASS"
            "CHECK: views_select_typed PASS"
            "CHECK: views_select_again PASS"
            "CHECK: views_select_right PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    forever95_add_qemu_test(
        NAME gui.views_arrange
        APP "${views_check_program}"
        ARGS /arrange
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.views_arrange"
            "CHECK: views_arrange_placed PASS"
            "CHECK: views_arrange_lined PASS"
            "CHECK: views_arrange_new PASS"
            "CHECK: views_arrange_grid PASS"
            "CHECK: views_arrange_auto PASS"
            "CHECK: views_arrange_sorted PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Lists on three threads at once, eight a thread three times over, as
    # folder windows on threads of their own will hold them (ADR-219).
    forever95_add_qemu_test(
        NAME gui.views_threads
        APP "${views_check_program}"
        ARGS /threads
        LABELS "gui;thread"
        EXPECT
            "TEST_BEGIN: gui.views_threads"
            "CHECK: views_threads_lists PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # msctls_statusbar32 as a folder window's (SHOTSW6): its place along the
    # bottom with a size grip, its parts, texts and simple mode (ADR-219).
    forever95_add_qemu_test(
        NAME gui.views_status
        APP "${views_check_program}"
        ARGS /status
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.views_status"
            "CHECK: views_status_placed PASS"
            "CHECK: views_status_parts PASS"
            "CHECK: views_status_texts PASS"
            "CHECK: views_status_simple PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # ToolbarWindow32 as Explorer's (SHOTSW5, SHOTSW14): twenty entries laid out
    # to 539, states read back, a click's command, and a tip asked of the
    # parent and shown below the pointer (ADR-219).
    forever95_add_qemu_test(
        NAME gui.views_toolbar
        APP "${views_check_program}"
        ARGS /toolbar
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.views_toolbar"
            "CHECK: views_toolbar_laid PASS"
            "CHECK: views_toolbar_states PASS"
            "CHECK: views_toolbar_click PASS"
            "CHECK: views_toolbar_tip PASS"
            "CHECK: views_toolbar_divider PASS"
            "CHECK: views_toolbar_owned PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The list's horizontal bar in details and list, details' header moving
    # with its rows; LVN_ITEMCHANGED's item and states; LVM_GETSELECTEDCOUNT.
    forever95_add_qemu_test(
        NAME gui.views_across
        APP "${views_check_program}"
        ARGS /across
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.views_across"
            "CHECK: views_across_details PASS"
            "CHECK: views_across_list PASS"
            "CHECK: views_across_changed PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The task band's buttons: floor(width / n) - 3 wide, 3 apart (SHOTSW20).
    forever95_add_qemu_test(
        NAME gui.views_tabs
        APP "${views_check_program}"
        ARGS /tabs
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.views_tabs"
            "CHECK: views_tabs_width PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # DDE between processes: an execute's command and a request's answer
    # carried in blocks between a DDEML client and a raw server in another
    # process, and the acknowledgement naming the client's own block (ADR-208).
    forever95_build_pe_fixture(
        NAME app_gui_dde_carry
        SOURCE app_gui_dde_carry.c
        DEF kernel32_gui_dde_carry.def
        LIBRARIES user32_gui_dde_carry.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_dde_carry_fixture)

    forever95_add_qemu_test(
        NAME gui.dde_carry
        APP "${gui_dde_carry_fixture}"
        LABELS "gui;process"
        EXPECT
            "TEST_BEGIN: gui.dde_carry"
            "CHECK: dde_carry_executed PASS"
            "CHECK: dde_carry_acked PASS"
            "CHECK: dde_carry_requested PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Windows 95's 0x0313: the system menu at a point, Maximize the default.
    forever95_build_pe_fixture(
        NAME app_gui_task_menu
        SOURCE app_gui_task_menu.c
        DEF kernel32_gui_task_menu.def
        LIBRARIES user32_gui_task_menu.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_task_menu_fixture)

    forever95_add_qemu_test(
        NAME gui.task_menu
        ALSO_CPU 486
        APP "${gui_task_menu_fixture}"
        LABELS "gui;thread"
        EXPECT
            "TEST_BEGIN: gui.task_menu"
            "CHECK: task_menu_placed PASS"
            "CHECK: task_menu_default PASS"
            "CHECK: task_menu_keyboard PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A BS_BITMAP push button: BM_SETIMAGE, BM_GETIMAGE, its picture drawn in
    # its middle and moved as it is pushed (ADR-220).
    forever95_build_pe_fixture(
        NAME app_gui_button_picture
        SOURCE app_gui_button_picture.c
        DEF kernel32_gui_button_picture.def
        LIBRARIES user32_gui_button_picture.def gdi32_gui_button_picture.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_button_picture_fixture)

    forever95_add_qemu_test(
        NAME gui.button_picture
        ALSO_CPU 486
        APP "${gui_button_picture_fixture}"
        LABELS "gui;gfx"
        EXPECT
            "TEST_BEGIN: gui.button_picture"
            "CHECK: button_picture_image PASS"
            "CHECK: button_picture_drawn PASS"
            "CHECK: button_picture_pushed PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # WaitForInputIdle on a child of the same program, and VkKeyScanA.
    forever95_build_pe_fixture(
        NAME app_gui_input_idle
        SOURCE app_gui_input_idle.c
        DEF kernel32_gui_input_idle.def
        LIBRARIES user32_gui_input_idle.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_input_idle_fixture)

    forever95_add_qemu_test(
        NAME gui.input_idle
        ALSO_CPU 486
        APP "${gui_input_idle_fixture}"
        LABELS "gui;process"
        EXPECT
            "TEST_BEGIN: gui.input_idle"
            "CHECK: input_idle_waited PASS"
            "CHECK: input_idle_bad_handle PASS"
            "CHECK: input_idle_key_scan PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Alt+Tab, Alt+Esc and Ctrl+Esc pressed with keybd_event, as Q84SWCH and
    # Q84HOOK measured them (ADR-218).
    forever95_build_pe_fixture(
        NAME app_gui_switch_keys
        SOURCE app_gui_switch_keys.c
        DEF kernel32_gui_switch_keys.def
        LIBRARIES user32_gui_switch_keys.def shell32_gui_shell_hook.def gdi32_gui_switch_keys.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_switch_keys_fixture)

    forever95_add_qemu_test(
        NAME gui.switch_keys
        ALSO_CPU 486
        APP "${gui_switch_keys_fixture}"
        LABELS "gui;input"
        EXPECT
            "TEST_BEGIN: gui.switch_keys"
            "CHECK: switch_box PASS"
            "CHECK: switch_tab PASS"
            "CHECK: switch_back PASS"
            "CHECK: switch_cancel PASS"
            "CHECK: switch_alt_escape PASS"
            "CHECK: switch_control_escape PASS"
            "CHECK: switch_step_back PASS"
            "CHECK: switch_lowered_uncovers PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # HSHELL_GETMINRECT sent to a task list on another thread at minimize and
    # restore, and the zoom to the button it writes (ADR-216).
    forever95_build_pe_fixture(
        NAME app_gui_min_rect
        SOURCE app_gui_min_rect.c
        DEF kernel32_gui_min_rect.def
        LIBRARIES user32_gui_min_rect.def shell32_gui_shell_hook.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_min_rect_fixture)

    forever95_add_qemu_test(
        NAME gui.min_rect
        ALSO_CPU 486
        APP "${gui_min_rect_fixture}"
        LABELS "gui;thread"
        EXPECT
            "TEST_BEGIN: gui.min_rect"
            "CHECK: min_rect_sent PASS"
            "CHECK: min_rect_restore PASS"
            "CHECK: min_rect_zoom PASS"
            "CHECK: min_rect_syscommand PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Shell_NotifyIconA and SHAppBarMessage against a tray of the fixture's
    # own, as Q85SHL2 measured them (ADR-217).
    forever95_build_pe_fixture(
        NAME app_gui_tray_protocol
        SOURCE app_gui_tray_protocol.c
        DEF kernel32_gui_tray_protocol.def
        LIBRARIES user32_gui_tray_protocol.def shell32_tray_protocol.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_tray_protocol_fixture)

    forever95_add_qemu_test(
        NAME gui.tray_protocol
        ALSO_CPU 486
        APP "${gui_tray_protocol_fixture}"
        LABELS "gui;thread"
        EXPECT
            "TEST_BEGIN: gui.tray_protocol"
            "CHECK: tray_absent PASS"
            "CHECK: tray_notify_icon PASS"
            "CHECK: tray_appbar_rect PASS"
            "CHECK: tray_appbar_bare PASS"
            "CHECK: tray_appbar_refused PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # CloseWindow as Q80SHL's close phase measured it: any live window
    # minimized, the activation moved even from a window that was not active, a
    # child's bar in its parent, another thread's window shown, minimized and
    # restored from here; and ShowWindow's SW_SHOWMAXIMIZED.
    forever95_build_pe_fixture(
        NAME app_gui_close_window
        SOURCE app_gui_close_window.c
        DEF kernel32_gui_close_window.def
        LIBRARIES user32_gui_close_window.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_close_window_fixture)

    forever95_add_qemu_test(
        NAME gui.close_window
        ALSO_CPU 486
        APP "${gui_close_window_fixture}"
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.close_window"
            "CHECK: close_shown_elsewhere PASS"
            "CHECK: close_active PASS"
            "CHECK: close_told PASS"
            "CHECK: close_minimized PASS"
            "CHECK: close_inactive PASS"
            "CHECK: close_child PASS"
            "CHECK: close_elsewhere PASS"
            "CHECK: close_boxless PASS"
            "CHECK: close_restored_elsewhere PASS"
            "CHECK: close_maximized PASS"
            "CHECK: close_dead PASS"
            "CHECK: close_stack_balance PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # CascadeWindows, TileWindows and SHELL32's ArrangeWindows (#184, by
    # ordinal only) on Q80SHL's windows and a parent's children, each held to
    # where Windows 95 put them; ArrangeIconicWindows closing a gap.
    forever95_build_pe_fixture(
        NAME app_gui_arrange
        SOURCE app_gui_arrange.c
        DEF kernel32_gui_arrange.def
        LIBRARIES user32_gui_arrange.def shell32_arrange.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_arrange_fixture)

    forever95_add_qemu_test(
        NAME gui.arrange
        ALSO_CPU 486
        APP "${gui_arrange_fixture}"
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.arrange"
            "CHECK: arrange_cascade PASS"
            "CHECK: arrange_cascade_rect PASS"
            "CHECK: arrange_tile PASS"
            "CHECK: arrange_tile_skip PASS"
            "CHECK: arrange_windows PASS"
            "CHECK: arrange_kids PASS"
            "CHECK: arrange_kids_cascade PASS"
            "CHECK: arrange_windows_kids PASS"
            "CHECK: arrange_iconic PASS"
            "CHECK: arrange_popup PASS"
            "CHECK: arrange_stack_balance PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # SHELL32's functions Windows 95 exports by ordinal only, imported by
    # their ordinals as TASKMAN and REGEDIT import them: PathSetDlgItemPath,
    # RegisterShellHook and SHFree (Q80SHL path, hook, shfree).
    forever95_build_pe_fixture(
        NAME app_shell_unnamed
        SOURCE app_shell_unnamed.c
        DEF kernel32_shell_unnamed.def
        LIBRARIES user32_shell_unnamed.def gdi32_shell_unnamed.def shell32_unnamed.def
        PROFILE minimal
        GUI
        OUT_VARIABLE shell_unnamed_fixture)

    forever95_add_qemu_test(
        NAME shell.unnamed
        ALSO_CPU 486
        APP "${shell_unnamed_fixture}"
        LABELS "gui;dll"
        EXPECT
            "TEST_BEGIN: shell.unnamed"
            "CHECK: unnamed_bound PASS"
            "CHECK: unnamed_no_font PASS"
            "CHECK: unnamed_path PASS"
            "CHECK: unnamed_hook PASS"
            "CHECK: unnamed_shfree PASS"
            "CHECK: unnamed_stack_balance PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # SHELL32 #61 RunFileDlg, imported by its ordinal as TASKMAN imports it:
    # Windows 95's Run box (Q80RISK run), a command run from it and kept, the
    # kept one offered, the flags, and a command that cannot start (Q92RUN).
    forever95_build_pe_fixture(
        NAME app_shell_run_box
        SOURCE app_shell_run_box.c
        DEF kernel32_shell_run_box.def
        LIBRARIES user32_shell_run_box.def advapi32_shell_run_box.def shell32_run_box.def
        PROFILE minimal
        GUI
        OUT_VARIABLE shell_run_box_fixture)

    forever95_add_qemu_test(
        NAME shell.run_box
        ALSO_CPU 486
        APP "${shell_run_box_fixture}"
        LABELS "gui;dll"
        EXPECT
            "TEST_BEGIN: shell.run_box"
            "CHECK: run_box_shape PASS"
            "CHECK: run_box_enable PASS"
            "CHECK: run_box_cancel PASS"
            "CHECK: run_box_run PASS"
            "CHECK: run_box_offered PASS"
            "CHECK: run_box_flags PASS"
            "CHECK: run_box_again PASS"
            "CHECK: run_box_missing PASS"
            "CHECK: run_box_stack_balance PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # SHELL32 #60 ExitWindowsDialog, imported by its ordinal as TASKMAN imports
    # it: the fake desktop, Windows 95's Shut Down box over it, a nested call
    # and a cancel (Q80RISK exit). Yes would end the session: the runtime
    # tests below end it through ExitWindowsEx instead.
    forever95_build_pe_fixture(
        NAME app_shell_exit_box
        SOURCE app_shell_exit_box.c
        DEF kernel32_shell_exit_box.def
        LIBRARIES user32_shell_exit_box.def gdi32_shell_exit_box.def shell32_exit_box.def
        PROFILE minimal
        GUI
        OUT_VARIABLE shell_exit_box_fixture)

    forever95_add_qemu_test(
        NAME shell.exit_box
        ALSO_CPU 486
        APP "${shell_exit_box_fixture}"
        LABELS "gui;dll"
        EXPECT
            "TEST_BEGIN: shell.exit_box"
            "CHECK: exit_box_fake_desktop PASS"
            "CHECK: exit_box_shape PASS"
            "CHECK: exit_box_dimmed PASS"
            "CHECK: exit_box_nested PASS"
            "CHECK: exit_box_cancel PASS"
            "CHECK: exit_box_stack_balance PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # A brush handed back cut to 16 bits, as TASKMAN's WM_CTLCOLORLISTBOX
    # answers, names its brush once the pool has been round (ADR-091).
    forever95_build_pe_fixture(
        NAME app_gui_cut_brush
        SOURCE app_gui_cut_brush.c
        DEF kernel32_gui_cut_brush.def
        LIBRARIES user32_gui_cut_brush.def gdi32_gui_cut_brush.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_cut_brush_fixture)

    forever95_add_qemu_test(
        NAME gui.cut_brush
        ALSO_CPU 486
        APP "${gui_cut_brush_fixture}"
        LABELS "gui;gfx"
        EXPECT
            "TEST_BEGIN: gui.cut_brush"
            "CHECK: cut_brush_named PASS"
            "CHECK: cut_brush_drawn PASS"
            "CHECK: cut_brush_gone PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # DrawAnimatedRects as Q80SHL called it: at once, animated for
    # IDANI_CAPTION, and refused (80:492-496).
    forever95_build_pe_fixture(
        NAME app_gui_animated_rects
        SOURCE app_gui_animated_rects.c
        DEF kernel32_gui_animated_rects.def
        LIBRARIES user32_gui_animated_rects.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_animated_rects_fixture)

    forever95_add_qemu_test(
        NAME gui.animated_rects
        ALSO_CPU 486
        APP "${gui_animated_rects_fixture}"
        LABELS "gui"
        EXPECT
            "TEST_BEGIN: gui.animated_rects"
            "CHECK: animated_at_once PASS"
            "CHECK: animated_caption PASS"
            "CHECK: animated_refused PASS"
            "CHECK: animated_stack_balance PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # ExitWindowsEx refused by a window: those asked are told the session goes
    # on, and nothing ends (ADR-203).
    forever95_build_pe_fixture(
        NAME app_user_end_session
        SOURCE app_user_end_session.c
        DEF kernel32_user_end_session.def
        LIBRARIES user32_user_end_session.def
        PROFILE minimal
        GUI
        OUT_VARIABLE user_end_session_fixture)

    forever95_add_qemu_test(
        NAME user.end_session
        ALSO_CPU 486
        APP "${user_end_session_fixture}"
        LABELS "gui;thread"
        EXPECT
            "TEST_BEGIN: user.end_session"
            "CHECK: end_session_refused PASS"
            "CHECK: end_session_told PASS"
            "CHECK: end_session_shut_down PASS"
            "CHECK: end_session_goes_on PASS"
            "CHECK: end_session_stack_balance PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # A shell that ends its session with ExitWindowsEx (ADR-203): a log off
    # has init start it again without asking, and its second start shuts
    # down; a restart shuts down and has the kernel restart the machine,
    # which the debug exit makes an end of QEMU. Init's console window stays
    # through the log off.
    forever95_build_pe_fixture(
        NAME app_session_shell
        SOURCE app_session_shell.c
        DEF kernel32_session_shell.def
        LIBRARIES user32_session_shell.def advapi32_session_shell.def
        PROFILE minimal
        GUI
        OUT_VARIABLE session_shell_fixture)

    forever95_add_runtime_test(
        NAME runtime.session_log_off
        INIT
        SHELL "${session_shell_fixture}"
        SHELL_ARGS "/logoff"
        CONSOLE_VIEW
        LABELS "runtime;gui"
        TIMEOUT 30
        EXPECT
            "INIT: starting app_session_shell.exe"
            "INIT: app_session_shell.exe ended, exit code 0"
            "INIT: the session ended; starting app_session_shell.exe again"
            "INIT: the session ended to shut down"
            "INIT: shutting down"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "INIT: press R"
            "exit code 1"
            "RUN: restart"
            "APP: fault"
            "PANIC:")

    # A session ended once is forgotten once init has asked: the shell's
    # second start ends by itself, and init asks again (ADR-203).
    forever95_add_runtime_test(
        NAME runtime.session_log_off_quit
        INIT
        SHELL "${session_shell_fixture}"
        SHELL_ARGS "/logoff /quit"
        INPUT "${CMAKE_CURRENT_SOURCE_DIR}/init/shut_down.txt"
        LABELS "runtime;gui"
        TIMEOUT 30
        EXPECT
            "INIT: the session ended; starting app_session_shell.exe again"
            "INIT: app_session_shell.exe ended, exit code 0"
            "INIT: press R to start app_session_shell.exe again, S to shut down"
            "INIT: shutting down"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: done"
        REJECT
            "INIT: the session ended to shut down"
            "exit code 1"
            "RUN: restart"
            "APP: fault"
            "PANIC:")

    forever95_add_runtime_test(
        NAME runtime.session_restart
        INIT
        SHELL "${session_shell_fixture}"
        SHELL_ARGS "/restart"
        CONSOLE_VIEW
        LABELS "runtime;gui"
        TIMEOUT 30
        EXPECT
            "INIT: starting app_session_shell.exe"
            "INIT: app_session_shell.exe ended, exit code 0"
            "INIT: the session ended to restart"
            "INIT: shutting down"
            "RUN: exited"
            "APP_EXIT: 0"
            "RUN: restart"
            "RUN: done"
        REJECT
            "INIT: press R"
            "starting app_session_shell.exe again"
            "exit code 1"
            "APP: fault"
            "PANIC:")

    # ShellExecuteA: a program started with parameters in a directory, a
    # document opened with the command the registry names, and the refusals
    # (ADR-190); the program's path in quotes, a directory that is not there,
    # and the last errors (Q79SHEX). On the shell's disk, whose list is a text
    # document.
    forever95_build_pe_fixture(
        NAME app_gui_shell_execute
        SOURCE app_gui_shell_execute.c
        DEF kernel32_gui_shell_execute.def
        LIBRARIES user32_gui_shell_execute.def advapi32_gui_shell_execute.def
                  shell32_gui_shell_execute.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_shell_execute_fixture)

    # SHELL.EXE's folder windows worked with the keys, as FILES.EXE was:
    # browsing, a folder made, renamed and deleted, a document opened, a
    # program started from a drive, and closing (ADR-227).
    forever95_build_pe_fixture(
        NAME app_gui_folder_keys
        SOURCE app_gui_folder_keys.c
        DEF kernel32_gui_folder_keys.def
        LIBRARIES user32_gui_folder_keys.def advapi32_gui_folder_keys.def
                  shell32_gui_folder_keys.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_folder_keys_fixture)

    # SHELL.EXE used as a person would (ADR-186): its taskbar and work area,
    # a program started from its Start menu, each window brought to the
    # front by its button, and Shut Down.
    forever95_build_pe_fixture(
        NAME app_gui_shell
        SOURCE app_gui_shell.c
        DEF kernel32_gui_shell.def
        LIBRARIES user32_gui_shell.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_shell_fixture)

    get_property(shell_disk GLOBAL PROPERTY FOREVER95_DISK_shell)
    # gui.folder_keys' C:: the shell disk, and C:\TOOLS holding a copy of the
    # fixture as FILESKID.EXE, a program only the disk has, which a folder
    # window starts from there (ADR-200).
    get_property(shell_manifest GLOBAL PROPERTY FOREVER95_DISK_MANIFEST_shell)
    get_property(shell_disk_sources GLOBAL PROPERTY FOREVER95_DISK_FILES_shell)
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/disks/folder_keys.txt"
        CONTENT "include ${shell_manifest}\ndir TOOLS\nfile TOOLS\\FILESKID.EXE ${gui_folder_keys_fixture}\n"
        @ONLY)
    forever95_build_disk(
        NAME folder_keys
        MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/disks/folder_keys.txt"
        FILES "${shell_manifest}" ${shell_disk_sources} "${gui_folder_keys_fixture}"
        OUT_VARIABLE folder_keys_disk)
    forever95_add_qemu_test(
        NAME gui.folder_keys
        APP "${gui_folder_keys_fixture}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_SHELL_PROGRAM}" "${folder_keys_disk}"
        TIMEOUT 90
        LABELS "gui;input;component"
        EXPECT
            "TEST_BEGIN: gui.folder_keys"
            "COMPONENT: fat ready"
            "CHECK: volume_offered PASS"
            "CHECK: folder_keys_browse PASS"
            "CHECK: folder_keys_make PASS"
            "CHECK: folder_keys_delete PASS"
            "CHECK: folder_keys_open PASS"
            "CHECK: folder_keys_program PASS"
            "CHECK: folder_keys_select PASS"
            "LOADED: C:\\TOOLS\\FILESKID.EXE"
            "CHECK: folder_keys_closed PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # gui.shell_execute's C:: the shell disk, and a copy of the fixture in
    # C:\WINDOWS that a name alone starts.
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/disks/shell_execute.txt"
        CONTENT "include ${shell_manifest}\ndir WINDOWS\nfile WINDOWS\\SHELLKID.EXE ${gui_shell_execute_fixture}\n"
        @ONLY)
    forever95_build_disk(
        NAME shell_execute
        MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/disks/shell_execute.txt"
        FILES "${shell_manifest}" ${shell_disk_sources} "${gui_shell_execute_fixture}"
        OUT_VARIABLE shell_execute_disk)
    forever95_add_qemu_test(
        NAME gui.shell_execute
        APP "${gui_shell_execute_fixture}"
        SYSTEM c_drive
        LIBRARIES "${shell_execute_disk}"
        TIMEOUT 30
        LABELS "gui;component"
        EXPECT
            "TEST_BEGIN: gui.shell_execute"
            "COMPONENT: fat ready"
            "CHECK: volume_offered PASS"
            "CHECK: shellexec_program PASS"
            "CHECK: shellexec_document PASS"
            "CHECK: shellexec_refused PASS"
            "CHECK: shellexec_quoted PASS"
            "CHECK: shellexec_no_directory PASS"
            "CHECK: shellexec_errors PASS"
            "CHECK: shellexec_bare PASS"
            "LOADED: C:\\WINDOWS\\SHELLKID.EXE"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # gui.taskbar's C:: the Start Menu's Programs holding one shortcut, to a
    # copy of the fixture as C:\WINDOWS\CHILD.EXE (ADR-221).
    string(CONCAT taskbar_manifest
        "dir WINDOWS\nfile WINDOWS\\CHILD.EXE ${gui_shell_fixture}\n"
        "dir \"WINDOWS\\Start Menu\"\ndir \"WINDOWS\\Start Menu\\Programs\"\n"
        "link \"WINDOWS\\Start Menu\\Programs\\Child.lnk\" WINDOWS\\CHILD.EXE\n")
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/disks/taskbar.txt"
        CONTENT "${taskbar_manifest}" @ONLY)
    forever95_build_disk(
        NAME taskbar
        MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/disks/taskbar.txt"
        FILES "${gui_shell_fixture}"
        OUT_VARIABLE taskbar_disk)
    forever95_add_qemu_test(
        NAME gui.taskbar
        APP "${gui_shell_fixture}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_SHELL_PROGRAM}" "${taskbar_disk}"
        TIMEOUT 60
        LABELS "gui;input;component"
        EXPECT
            "TEST_BEGIN: gui.taskbar"
            "COMPONENT: fat ready"
            "CHECK: volume_offered PASS"
            "CHECK: shell_bar PASS"
            "CHECK: shell_started PASS"
            "CHECK: shell_buttons PASS"
            "CHECK: shell_shut_down PASS"
            "CHECK: shell_minimize PASS"
            "CHECK: shell_topmost PASS"
            "CHECK: shell_band PASS"
            "CHECK: shell_tips PASS"
            "CHECK: shell_start_keys PASS"
            "CHECK: shell_tree PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "FAIL_REASON:"
            "PANIC:"
            "USER_EXCEPTION:")

    # SHELL.EXE's desktop, read as SHOTSD read Explorer's (ADR-220).
    forever95_build_pe_fixture(
        NAME app_gui_desktop
        SOURCE app_gui_desktop.c
        DEF kernel32_gui_desktop.def
        LIBRARIES user32_gui_desktop.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_desktop_fixture)

    forever95_add_qemu_test(
        NAME gui.desktop
        APP "${gui_desktop_fixture}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_SHELL_PROGRAM}" "${shell_disk}"
        TIMEOUT 60
        LABELS "gui;component"
        EXPECT
            "TEST_BEGIN: gui.desktop"
            "CHECK: desktop_progman PASS"
            "CHECK: desktop_view PASS"
            "CHECK: desktop_items PASS"
            "CHECK: desktop_state PASS"
            "CHECK: desktop_menus PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # What SHELL32 tells a shell's desktop (ADR-228), to a Progman window of
    # the fixture's own: ShellExecuteA on a folder sends it the folder and
    # answers at once; no desktop, or one that does not take it, leaves a
    # folder answered as before; SHChangeNotify's paths, lists and values, and
    # the bin's icon turning full under SHFileOperationA.
    forever95_build_pe_fixture(
        NAME app_gui_shell_folders
        SOURCE app_gui_shell_folders.c
        DEF kernel32_gui_shell_folders.def
        LIBRARIES user32_gui_shell_folders.def shell32_gui_shell_folders.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_shell_folders_fixture)

    get_property(shell_folders_disk GLOBAL PROPERTY FOREVER95_DISK_desktop_files)
    forever95_add_qemu_test(
        NAME gui.shell_folders
        APP "${gui_shell_folders_fixture}"
        SYSTEM c_drive
        LIBRARIES "${shell_folders_disk}"
        LABELS "gui;component"
        EXPECT
            "TEST_BEGIN: gui.shell_folders"
            "CHECK: shell_folders_sent PASS"
            "CHECK: shell_folders_refused PASS"
            "CHECK: shell_folders_change_path PASS"
            "CHECK: shell_folders_change_list PASS"
            "CHECK: shell_folders_bin PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The Recycle Bin's verbs a shell reaches through private calls (ADR-229):
    # files listed, put back into a folder made again and onto a taken name,
    # deleted for good, and the bin emptied, each box answered Yes and
    # counted; an open file that cannot go is not counted and leaves an empty
    # bin empty, its icon too; an Empty of one file names it in its box.
    forever95_build_pe_fixture(
        NAME app_shell_bin_verbs
        SOURCE app_shell_bin_verbs.c
        DEF kernel32_shell_bin_verbs.def
        LIBRARIES user32_shell_bin_verbs.def shell32_shell_bin_verbs.def
                  advapi32_shell_bin_verbs.def
        PROFILE minimal
        GUI
        OUT_VARIABLE shell_bin_verbs_fixture)

    forever95_add_qemu_test(
        NAME shell.bin_verbs
        APP "${shell_bin_verbs_fixture}"
        SYSTEM c_drive
        LIBRARIES "${shell_test_disk}"
        TIMEOUT 60
        LABELS "gui;component"
        EXPECT
            "TEST_BEGIN: shell.bin_verbs"
            "CHECK: bin_verbs_list PASS"
            "CHECK: bin_verbs_restore PASS"
            "CHECK: bin_verbs_delete PASS"
            "CHECK: bin_verbs_empty PASS"
            "CHECK: bin_verbs_kept_empty PASS"
            "CHECK: bin_verbs_refused PASS"
            "CHECK: bin_verbs_one PASS"
            "CHECK: bin_verbs_replace_box PASS"
            "CHECK: bin_verbs_read_only PASS"
            "CHECK: bin_verbs_special_box PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The taskbar under a window over the whole screen with no system menu, as
    # Paint's View Bitmap had it (SHOTSPA8), and back on top after it.
    forever95_build_pe_fixture(
        NAME app_gui_full_screen
        SOURCE app_gui_full_screen.c
        DEF kernel32_gui_full_screen.def
        LIBRARIES user32_gui_full_screen.def gdi32_gui_full_screen.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_full_screen_fixture)

    forever95_add_qemu_test(
        NAME gui.full_screen
        APP "${gui_full_screen_fixture}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_SHELL_PROGRAM}" "${shell_test_disk}"
        TIMEOUT 90
        LABELS "gui;component"
        EXPECT
            "TEST_BEGIN: gui.full_screen"
            "CHECK: full_screen_topmost PASS"
            "CHECK: full_screen_under PASS"
            "CHECK: full_screen_back PASS"
            "CHECK: full_screen_menued PASS"
            "CHECK: full_screen_over_desktop PASS"
            "CHECK: full_screen_button PASS"
            "CHECK: full_screen_covered PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # SHFileOperationA copying a file onto its own folder (Q100BINC): renamed
    # "Copy of" with FOF_RENAMEONCOLLISION and its one mapping handed back and
    # freed; with no flags DE_SAMEFILE after one error box, the file kept;
    # renamed "Copy (2) of" the next time.
    forever95_build_pe_fixture(
        NAME app_shell_copy_self
        SOURCE app_shell_copy_self.c
        DEF kernel32_shell_copy_self.def
        LIBRARIES user32_shell_copy_self.def shell32_shell_copy_self.def
        PROFILE minimal
        GUI
        OUT_VARIABLE shell_copy_self_fixture)

    forever95_add_qemu_test(
        NAME shell.copy_self
        APP "${shell_copy_self_fixture}"
        SYSTEM c_drive
        LIBRARIES "${shell_test_disk}"
        TIMEOUT 60
        LABELS "gui;component"
        EXPECT
            "TEST_BEGIN: shell.copy_self"
            "CHECK: copy_self_renamed PASS"
            "CHECK: copy_self_refused PASS"
            "CHECK: copy_self_numbered PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # ShellExecuteA finding a program by App Paths, as Windows 95's WRITE.EXE
    # starts "wordpad.exe" (PROVISIONAL): by its name with .EXE and alone,
    # with App Paths' Path before the child's PATH; and the entries Windows
    # 95's own setup makes for WordPad and Paint. The kid is also a boot
    # module, found by its name when App Paths names a file that is not there.
    forever95_build_pe_fixture(
        NAME app_app_paths_kid
        SOURCE app_app_paths_kid.c
        DEF kernel32_app_paths_kid.def
        PROFILE minimal
        OUT_VARIABLE app_paths_kid_fixture)
    forever95_build_pe_fixture(
        NAME app_app_paths
        SOURCE app_app_paths.c
        DEF kernel32_app_paths.def
        LIBRARIES advapi32_app_paths.def shell32_app_paths.def
        PROFILE minimal
        GUI
        OUT_VARIABLE app_paths_fixture)

    set(app_paths_manifest "${CMAKE_CURRENT_BINARY_DIR}/disks/app_paths.txt")
    file(WRITE "${app_paths_manifest}"
         "dir APPS\n"
         "dir APPS\\SUB\n"
         "dir APPS\\LIB\n"
         "file APPS\\SUB\\APPKID.EXE ${app_paths_kid_fixture}\n")
    forever95_build_disk(
        NAME app_paths
        MANIFEST "${app_paths_manifest}"
        FILES "${app_paths_kid_fixture}"
        OUT_VARIABLE app_paths_disk)

    forever95_add_qemu_test(
        NAME shell.app_paths
        APP "${app_paths_fixture}"
        SYSTEM c_drive
        LIBRARIES "${app_paths_disk}" "${app_paths_kid_fixture}"
        TIMEOUT 60
        LABELS "gui;component"
        EXPECT
            "TEST_BEGIN: shell.app_paths"
            "LOADED: C:\\APPS\\SUB\\APPKID.EXE"
            "CHECK: app_paths_exe PASS"
            "CHECK: app_paths_bare PASS"
            "CHECK: app_paths_path PASS"
            "CHECK: app_paths_gone PASS"
            "CHECK: app_paths_defaults PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # A shortcut's picture: its target's icon with SHELL32's arrow over its
    # bottom left, and SHGFI_LINKOVERLAY laying the arrow over any (Q85SHL2).
    forever95_build_pe_fixture(
        NAME app_shell_link_icon
        SOURCE app_shell_link_icon.c
        DEF kernel32_shell_link_icon.def
        LIBRARIES user32_shell_link_icon.def gdi32_shell_link_icon.def
                  shell32_shell_link_icon.def
        PROFILE minimal
        GUI
        OUT_VARIABLE shell_link_icon_fixture)

    get_property(link_icon_test_disk GLOBAL PROPERTY FOREVER95_DISK_link_icon)
    forever95_add_qemu_test(
        NAME shell.link_icon
        APP "${shell_link_icon_fixture}"
        SYSTEM c_drive
        LIBRARIES "${link_icon_test_disk}"
        TIMEOUT 60
        LABELS "gui;component"
        EXPECT
            "TEST_BEGIN: shell.link_icon"
            "CHECK: volume_offered PASS"
            "CHECK: shell_link_icon_picture PASS"
            "CHECK: shell_link_icon_flag PASS"
            "CHECK: shell_link_icon_target PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # SHELL.EXE's folder windows as they open (ADR-227): one a folder, each on a
    # thread of its own, sized and placed as run 11 measured, found again in
    # any spelling and restored, Backspace bringing up the parent's, and every
    # one gone at its close.
    forever95_build_pe_fixture(
        NAME app_gui_folder_open
        SOURCE app_gui_folder_open.c
        DEF kernel32_gui_folder_open.def
        LIBRARIES user32_gui_folder_open.def shell32_gui_folder_open.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_folder_open_fixture)

    get_property(folders_test_disk GLOBAL PROPERTY FOREVER95_DISK_folders)
    forever95_add_qemu_test(
        NAME gui.folder_open
        APP "${gui_folder_open_fixture}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_SHELL_PROGRAM}" "${folders_test_disk}"
        TIMEOUT 90
        LABELS "gui;component"
        EXPECT
            "TEST_BEGIN: gui.folder_open"
            "CHECK: folder_open_one PASS"
            "CHECK: folder_open_sizes PASS"
            "CHECK: folder_open_spellings PASS"
            "CHECK: folder_open_restored PASS"
            "CHECK: folder_open_parent PASS"
            "CHECK: folder_open_closed PASS"
            "CHECK: folder_open_focus PASS"
            "CHECK: folder_open_later PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # What SHELL.EXE's folder windows show (ADR-227): Details' columns and
    # texts, sorting by a header's click and by Arrange Icons, the four views,
    # the status bar's counts, Refresh, and My Computer's drive.
    forever95_build_pe_fixture(
        NAME app_gui_folder_views
        SOURCE app_gui_folder_views.c
        DEF kernel32_gui_folder_views.def
        LIBRARIES user32_gui_folder_views.def shell32_gui_folder_views.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_folder_views_fixture)

    forever95_add_qemu_test(
        NAME gui.folder_views
        APP "${gui_folder_views_fixture}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_SHELL_PROGRAM}" "${folders_test_disk}"
        TIMEOUT 90
        LABELS "gui;component"
        EXPECT
            "TEST_BEGIN: gui.folder_views"
            "CHECK: folder_views_columns PASS"
            "CHECK: folder_views_texts PASS"
            "CHECK: folder_views_sorted PASS"
            "CHECK: folder_views_arranged PASS"
            "CHECK: folder_views_modes PASS"
            "CHECK: folder_views_status PASS"
            "CHECK: folder_views_refresh PASS"
            "CHECK: folder_views_drives PASS"
            "CHECK: folder_views_styles PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # What SHELL.EXE's folder windows keep of themselves (ADR-227): a stream
    # with run 11's bytes, DirectoryCols, the window as it was when opened
    # again, a new folder's defaults, and our StreamMRU's sixteen.
    forever95_build_pe_fixture(
        NAME app_gui_folder_streams
        SOURCE app_gui_folder_streams.c
        DEF kernel32_gui_folder_streams.def
        LIBRARIES user32_gui_folder_streams.def shell32_gui_folder_streams.def
                  advapi32_gui_folder_streams.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_folder_streams_fixture)

    forever95_add_qemu_test(
        NAME gui.folder_streams
        APP "${gui_folder_streams_fixture}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_SHELL_PROGRAM}" "${folders_test_disk}"
        TIMEOUT 120
        LABELS "gui;component"
        EXPECT
            "TEST_BEGIN: gui.folder_streams"
            "CHECK: folder_streams_kept PASS"
            "CHECK: folder_streams_columns PASS"
            "CHECK: folder_streams_again PASS"
            "CHECK: folder_streams_new PASS"
            "CHECK: folder_streams_cap PASS"
            "CHECK: folder_streams_bars_first PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # SHELL.EXE's folder windows' bars and menus (ADR-227): the toolbar and its
    # tips, the address box and a pick from it, the context menus, a row's
    # help in the status bar, and the toolbar kept.
    forever95_build_pe_fixture(
        NAME app_gui_folder_bars
        SOURCE app_gui_folder_bars.c
        DEF kernel32_gui_folder_bars.def
        LIBRARIES user32_gui_folder_bars.def shell32_gui_folder_bars.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_folder_bars_fixture)

    forever95_add_qemu_test(
        NAME gui.folder_bars
        APP "${gui_folder_bars_fixture}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_SHELL_PROGRAM}" "${folders_test_disk}"
        TIMEOUT 120
        LABELS "gui;component"
        EXPECT
            "TEST_BEGIN: gui.folder_bars"
            "CHECK: folder_bars_toolbar PASS"
            "CHECK: folder_bars_views PASS"
            "CHECK: folder_bars_tip PASS"
            "CHECK: folder_bars_address PASS"
            "CHECK: folder_bars_pick PASS"
            "CHECK: folder_bars_menus PASS"
            "CHECK: folder_bars_help PASS"
            "CHECK: folder_bars_kept PASS"
            "CHECK: folder_bars_tree PASS"
            "CHECK: folder_bars_address_tip PASS"
            "CHECK: folder_bars_verb_help PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # Changing files in SHELL.EXE's folder windows (ADR-227): rename and its
    # three refusals, New, Delete into the bin and Shift+Del for good, Select
    # All's question with a hidden file, and Invert Selection.
    forever95_build_pe_fixture(
        NAME app_gui_folder_files
        SOURCE app_gui_folder_files.c
        DEF kernel32_gui_folder_files.def
        LIBRARIES user32_gui_folder_files.def shell32_gui_folder_files.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_folder_files_fixture)

    forever95_add_qemu_test(
        NAME gui.folder_files
        APP "${gui_folder_files_fixture}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_SHELL_PROGRAM}" "${folders_test_disk}"
        TIMEOUT 120
        LABELS "gui;component"
        EXPECT
            "TEST_BEGIN: gui.folder_files"
            "CHECK: folder_files_renamed PASS"
            "CHECK: folder_files_refused PASS"
            "CHECK: folder_files_new PASS"
            "CHECK: folder_files_deleted PASS"
            "CHECK: folder_files_for_good PASS"
            "CHECK: folder_files_select_all PASS"
            "CHECK: folder_files_inverted PASS"
            "CHECK: folder_files_case PASS"
            "CHECK: folder_files_numbered PASS"
            "CHECK: folder_files_focused_first PASS"
            "CHECK: folder_files_foreground PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # SHELL.EXE's folder windows and desktop keeping up with the disk (ADR-227;
    # Q98NOT1-4): names after about two seconds, sizes at F5 or when
    # SHChangeNotify names them, a hidden file dropped, a window whose folder
    # is renamed closed, and the desktop's own folder followed.
    forever95_build_pe_fixture(
        NAME app_gui_folder_refresh
        SOURCE app_gui_folder_refresh.c
        DEF kernel32_gui_folder_refresh.def
        LIBRARIES user32_gui_folder_refresh.def shell32_gui_folder_refresh.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_folder_refresh_fixture)

    forever95_add_qemu_test(
        NAME gui.folder_refresh
        APP "${gui_folder_refresh_fixture}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_SHELL_PROGRAM}" "${folders_test_disk}"
        TIMEOUT 120
        LABELS "gui;component"
        EXPECT
            "TEST_BEGIN: gui.folder_refresh"
            "CHECK: folder_refresh_names PASS"
            "CHECK: folder_refresh_keyed PASS"
            "CHECK: folder_refresh_notified PASS"
            "CHECK: folder_refresh_folder_gone PASS"
            "CHECK: folder_refresh_desktop PASS"
            "CHECK: folder_refresh_prompt PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # The Recycle Bin's window (ADR-227, ADR-229): Details with its five
    # columns, items deleted meanwhile, Restore, Delete and Empty with their
    # boxes, and the desktop's bin offering Empty only while full.
    forever95_build_pe_fixture(
        NAME app_gui_recycle_window
        SOURCE app_gui_recycle_window.c
        DEF kernel32_gui_recycle_window.def
        LIBRARIES user32_gui_recycle_window.def shell32_gui_recycle_window.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_recycle_window_fixture)

    forever95_add_qemu_test(
        NAME gui.recycle_window
        APP "${gui_recycle_window_fixture}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_SHELL_PROGRAM}" "${folders_test_disk}"
        TIMEOUT 120
        LABELS "gui;component"
        EXPECT
            "TEST_BEGIN: gui.recycle_window"
            "CHECK: recycle_window_opened PASS"
            "CHECK: recycle_window_listed PASS"
            "CHECK: recycle_window_desktop PASS"
            "CHECK: recycle_window_restored PASS"
            "CHECK: recycle_window_deleted PASS"
            "CHECK: recycle_window_emptied PASS"
            "CHECK: recycle_window_followed PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # SHELL.EXE's Program Manager DDE (ADR-230), as an installer speaks it:
    # a group made with its window, an item's shortcut written, ten
    # arguments refused, a command line in quotes kept whole, the requests,
    # and the deletes.
    forever95_build_pe_fixture(
        NAME app_gui_progman
        SOURCE app_gui_progman.c
        DEF kernel32_gui_progman.def
        LIBRARIES user32_gui_progman.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_progman_fixture)

    forever95_add_qemu_test(
        NAME gui.progman
        APP "${gui_progman_fixture}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_SHELL_PROGRAM}" "${folders_test_disk}"
        TIMEOUT 90
        LABELS "gui;component"
        EXPECT
            "TEST_BEGIN: gui.progman"
            "CHECK: progman_connected PASS"
            "CHECK: progman_group PASS"
            "CHECK: progman_item PASS"
            "CHECK: progman_requested PASS"
            "CHECK: progman_deleted PASS"
            "CHECK: progman_quoted PASS"
            "CHECK: progman_followed PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # SHELL.EXE's desktop with the desktop folder's files: shown, renamed with
    # F2, a new folder made and renamed, one sent to the Recycle Bin, Auto
    # Arrange set (ADR-220).
    forever95_build_pe_fixture(
        NAME app_gui_desktop_files
        SOURCE app_gui_desktop_files.c
        DEF kernel32_gui_desktop_files.def
        LIBRARIES user32_gui_desktop_files.def shell32_gui_desktop_files.def
        PROFILE minimal
        GUI
        OUT_VARIABLE gui_desktop_files_fixture)

    get_property(desktop_files_disk GLOBAL PROPERTY FOREVER95_DISK_desktop_files)
    forever95_add_qemu_test(
        NAME gui.desktop_files
        APP "${gui_desktop_files_fixture}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_SHELL_PROGRAM}" "${desktop_files_disk}"
        TIMEOUT 60
        LABELS "gui;component"
        EXPECT
            "TEST_BEGIN: gui.desktop_files"
            "CHECK: desktop_files_listed PASS"
            "CHECK: desktop_files_renamed PASS"
            "CHECK: desktop_files_new PASS"
            "CHECK: desktop_files_deleted PASS"
            "CHECK: desktop_files_arrange PASS"
            "CHECK: desktop_files_special PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION:")

    # T7: a window placed and brought to the front by another process, as
    # Q57CON does to its console's window.
    forever95_build_pe_fixture(
        NAME app_gui_foreign
        SOURCE app_gui_foreign.c
        DEF kernel32_gui_foreign.def
        LIBRARIES user32_foreign.def
        PROFILE minimal
        OUT_VARIABLE gui_foreign_fixture)

    set(foreign_window_expect
        "CHECK: foreign_mover_exited PASS"
        "CHECK: foreign_mover_found PASS"
        "CHECK: foreign_mover_placed PASS"
        "CHECK: foreign_mover_foreground PASS"
        "CHECK: foreign_owner_waited PASS"
        "CHECK: foreign_owner_exited PASS"
        "CHECK: foreign_owner_activated PASS"
        "CHECK: foreign_owner_focused PASS"
        "CHECK: foreign_owner_moved PASS"
        "CHECK: gui_released PASS"
        "TEST_RESULT: PASS")
    set(foreign_window_reject
        "APP: fault"
        "PANIC:"
        "USER_EXCEPTION:")

    forever95_add_qemu_test(
        NAME gui.foreign_window
        DIRECT
        ALSO_CPU 486
        APP "${gui_foreign_fixture}"
        ARGS "owner"
        NEXT_APP "${gui_foreign_fixture}"
        NEXT_ARGS "mover"
        LABELS "gui;gfx;process"
        EXPECT
            "GUI_FRAME_HASH: scene=foreign_window fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_FOREIGN_WINDOW_SHA256}"
            ${foreign_window_expect}
        REJECT ${foreign_window_reject})

    # The same with the owner brought forward first and moved after: only the
    # move's own repair can draw its frame at its new place, which its own
    # thread does from its BeginPaint.
    forever95_add_qemu_test(
        NAME gui.foreign_window_front
        SUITE gui.foreign_window
        DIRECT
        APP "${gui_foreign_fixture}"
        ARGS "owner"
        NEXT_APP "${gui_foreign_fixture}"
        NEXT_ARGS "mover front"
        LABELS "gui;gfx;process"
        EXPECT
            "GUI_FRAME_HASH: scene=foreign_window fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_FOREIGN_WINDOW_SHA256}"
            ${foreign_window_expect}
        REJECT ${foreign_window_reject})

    # The owner moved from under the mover's window and left there: the
    # corner of its frame the mover's window covered is drawn at its new
    # place by its own thread, from what the move left owed.
    set(foreign_stay_expect
        "CHECK: foreign_both_waiting PASS"
        "CHECK: foreign_close_requested PASS"
        "CHECK: foreign_mover_exited PASS"
        "CHECK: foreign_mover_found PASS"
        "CHECK: foreign_mover_placed PASS"
        "CHECK: foreign_owner_exited PASS"
        "CHECK: thread_frames PASS"
        "CHECK: gui_released PASS"
        "TEST_RESULT: PASS")

    forever95_add_qemu_test(
        NAME gui.foreign_stay
        DIRECT
        APP "${gui_foreign_fixture}"
        ARGS "owner"
        NEXT_APP "${gui_foreign_fixture}"
        NEXT_ARGS "mover stay"
        LABELS "gui;gfx;process"
        EXPECT
            "GUI_FRAME_HASH: scene=foreign_moved fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_FOREIGN_MOVED_SHA256}"
            ${foreign_stay_expect}
        REJECT ${foreign_window_reject})

    forever95_add_qemu_test(
        NAME gui.foreign_stay_screendump
        APP "${gui_foreign_fixture}"
        ARGS "owner"
        NEXT_APP "${gui_foreign_fixture}"
        NEXT_ARGS "mover stay"
        SCREENDUMP "${FOREVER95_SCENE_FOREIGN_MOVED_SHA256}"
        LABELS "gui;gfx;process"
        EXPECT
            "GUI: desktop multiboot-fb"
            ${foreign_stay_expect}
        REJECT ${foreign_window_reject})

    # The same on the screen GRUB set up, where QEMU's own screenshot has to agree.
    forever95_add_qemu_test(
        NAME gui.foreign_window_screendump
        APP "${gui_foreign_fixture}"
        ARGS "owner"
        NEXT_APP "${gui_foreign_fixture}"
        NEXT_ARGS "mover"
        SCREENDUMP "${FOREVER95_SCENE_FOREIGN_WINDOW_SHA256}"
        LABELS "gui;gfx;process"
        EXPECT
            "GUI: desktop multiboot-fb"
            ${foreign_window_expect}
        REJECT ${foreign_window_reject})

    # The same on the screen GRUB set up, where QEMU's own screenshot of
    # scene D has to agree.
    forever95_add_qemu_test(
        NAME gui.mvp2_screendump
        APP "${gui_overlap_fixture}"
        ARGS "40 40 hold 2"
        NEXT_APP "${gui_overlap_fixture}"
        NEXT_ARGS "200 120 close"
        SCREENDUMP "${FOREVER95_SCENE_MVP2_D_SHA256}"
        LABELS "gui;gfx;process"
        EXPECT
            "GUI: desktop multiboot-fb"
            "GUI_FRAME_READY: scene=mvp2_d"
            ${mvp2_scenes}
            ${mvp2_expect}
        REJECT ${mvp2_reject})

    # The upper process faults in its window procedure instead. Its window
    # goes with it and the corner is repainted the same way, but nothing
    # hands the foreground back, as when Q09EXPOS's child exited.
    forever95_add_qemu_test(
        NAME gui.mvp2_fault
        DIRECT
        APP "${gui_overlap_fixture}"
        ARGS "40 40 hold 1 fault"
        NEXT_APP "${gui_overlap_fixture}"
        NEXT_ARGS "200 120 close fault"
        LABELS "gui;gfx;process"
        EXPECT
            "GUI_FRAME_HASH: scene=mvp2_fault_c fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_MVP2_C_SHA256}"
            "GUI_FRAME_HASH: scene=mvp2_fault_d fmt=rgb24 w=640 h=480 sha256=${FOREVER95_SCENE_MVP2_FAULT_D_SHA256}"
            "USER_EXCEPTION: pid=2"
            "PROCESS_EXIT: pid=2 reason=exception code=C0000005"
            "CHECK: mvp2_rounds PASS"
            "CHECK: mvp2_lower_waited PASS"
            "CHECK: mvp2_scenes PASS"
            "CHECK: mvp2_close_requested PASS"
            "CHECK: mvp2_lower_exited PASS"
            "CHECK: mvp2_lower_class PASS"
            "CHECK: mvp2_lower_painted PASS"
            "CHECK: mvp2_lower_repainted PASS"
            "CHECK: mvp2_lower_posts_arrived PASS"
            "CHECK: mvp2_lower_activation PASS"
            "CHECK: thread_frames PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "USER_EXCEPTION: pid=1")

    # A window procedure that faults while CreateWindowExA is sending it
    # WM_CREATE ends that process alone, which takes everything it had in the
    # window system with it; a preserved window program then runs.
    forever95_build_pe_fixture(
        NAME app_gui_fault
        SOURCE app_gui_fault.c
        DEF kernel32_gui.def
        LIBRARIES user32_fault.def
        PROFILE minimal
        OUT_VARIABLE gui_fault_fixture)

    forever95_add_qemu_test(
        NAME gui.fault_then_run
        SUITE process.fault_then_run
        APP "${gui_fault_fixture}"
        NEXT_APP "${FOREVER95_W95T_U09TIME}"
        NEXT_ARGS "/auto"
        LABELS "gui;process"
        EXPECT
            "APP: entered"
            "USER_EXCEPTION: pid=1 tid="
            "PROCESS_EXIT: pid=1 reason=exception code=C0000005"
            "CHECK: first_faulted PASS"
            "CHECK: fault_reclaimed PASS"
            "CHECK: fault_gui_released PASS"
            "APP_STDOUT: W95T|U09TIME|PASS"
            "APP_EXIT: 0"
            "CHECK: next_new_pid PASS"
            "CHECK: good_after_fault PASS"
            "CHECK: gui_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "CPU_EXCEPTION:"
            "PANIC:"
            "FAIL_REASON:")

    forever95_add_qemu_test(
        NAME gui.class_probe
        APP "${gui_class_probe_fixture}"
        LABELS "gui;negative"
        EXPECT_FAILURE
        EXPECT
            "APP: entered"
            "GUI: GuiOpClassProbe blocked, which only a blocking wait may"
            "PANIC: a GUI operation broke its synchronization class"
        REJECT
            "CHECK: gui_class_enforced"
            "APP_EXIT:")
endif()

# The V86 monitor stays small (ADR-270): its objects add at most 8 KiB to a
# kernel, and the check refuses a limit they are over.
add_test(NAME build.vm86_size
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tools/vm86_size.py" "${CMAKE_OBJDUMP}" 8192
            "$<TARGET_OBJECTS:forever95_core>")
set_tests_properties(build.vm86_size PROPERTIES
    LABELS "audit"
    PASS_REGULAR_EXPRESSION "VM86_SIZE: PASS")
add_test(NAME build.vm86_size_rejects
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tools/vm86_size.py" "${CMAKE_OBJDUMP}" 16
            "$<TARGET_OBJECTS:forever95_core>")
set_tests_properties(build.vm86_size_rejects PROPERTIES
    LABELS "audit"
    PASS_REGULAR_EXPRESSION "VM86_SIZE: FAIL [0-9]+ bytes")

# The audit is only worth something if it can refuse, so it is also run over
# an object made of nothing but what it must refuse.
set(FOREVER95_AUDIT_FORBIDDEN "${CMAKE_CURRENT_BINARY_DIR}/audit/forbidden.o")
add_custom_command(
    OUTPUT "${FOREVER95_AUDIT_FORBIDDEN}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/audit"
    COMMAND "${CMAKE_ASM_COMPILER}" -c "${CMAKE_CURRENT_SOURCE_DIR}/audit/forbidden.S"
            -o "${FOREVER95_AUDIT_FORBIDDEN}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/audit/forbidden.S"
    COMMENT "Assembling the i386 audit's forbidden sample"
    VERBATIM)
add_custom_target(audit_forbidden ALL DEPENDS "${FOREVER95_AUDIT_FORBIDDEN}")

add_test(NAME build.i386_audit_rejects
    COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/audit_i386.py"
            --objdump "${CMAKE_OBJDUMP}" --elf "${FOREVER95_AUDIT_FORBIDDEN}")
set_tests_properties(build.i386_audit_rejects PROPERTIES
    LABELS "audit"
    PASS_REGULAR_EXPRESSION "I386_AUDIT: FAIL forbidden=bswap,cmov,cmpxchg,cpuid,xmm\n")

# The runtime kernel links no test code (ADR-063). The audit is run over the
# test kernel as well, which must fail it, so that it is known to be able to.
set(FOREVER95_PROFILE_AUDIT "${CMAKE_SOURCE_DIR}/tools/audit_profile.py" --nm "${CMAKE_NM}")

add_custom_target(check-profile
    COMMAND ${Python3_EXECUTABLE} ${FOREVER95_PROFILE_AUDIT} $<TARGET_FILE:forever95.elf>
    DEPENDS forever95.elf
    COMMENT "Checking that the runtime kernel links no test code"
    VERBATIM)

add_test(NAME build.profile_audit
    COMMAND ${Python3_EXECUTABLE} ${FOREVER95_PROFILE_AUDIT} $<TARGET_FILE:forever95.elf>)
set_tests_properties(build.profile_audit PROPERTIES
    LABELS "audit"
    PASS_REGULAR_EXPRESSION "PROFILE_AUDIT: PASS")

add_test(NAME build.profile_audit_rejects
    COMMAND ${Python3_EXECUTABLE} ${FOREVER95_PROFILE_AUDIT} $<TARGET_FILE:kernel.elf>)
set_tests_properties(build.profile_audit_rejects PROPERTIES
    LABELS "audit"
    PASS_REGULAR_EXPRESSION "PROFILE_AUDIT: FAIL test_symbols=")

# A serial build links no graphics code (ADR-068). A GUI build's kernels must
# fail the same audit, so that it is known to be able to.
set(FOREVER95_SERIAL_AUDIT ${FOREVER95_PROFILE_AUDIT} --forbid gui
    $<TARGET_FILE:kernel.elf> $<TARGET_FILE:forever95.elf>)

if(FOREVER95_GUI)
    add_custom_target(check-serial
        COMMAND ${CMAKE_COMMAND} -E echo "check-serial: a GUI build, nothing to check"
        VERBATIM)

    add_test(NAME build.serial_audit_rejects
        COMMAND ${Python3_EXECUTABLE} ${FOREVER95_SERIAL_AUDIT})
    set_tests_properties(build.serial_audit_rejects PROPERTIES
        LABELS "audit"
        PASS_REGULAR_EXPRESSION "SERIAL_AUDIT: FAIL gui_symbols=")
else()
    add_custom_target(check-serial
        COMMAND ${Python3_EXECUTABLE} ${FOREVER95_SERIAL_AUDIT}
        DEPENDS kernel.elf forever95.elf
        COMMENT "Checking that a serial build links no graphics code"
        VERBATIM)

    add_test(NAME build.serial_audit
        COMMAND ${Python3_EXECUTABLE} ${FOREVER95_SERIAL_AUDIT})
    set_tests_properties(build.serial_audit PROPERTIES
        LABELS "audit"
        PASS_REGULAR_EXPRESSION "SERIAL_AUDIT: PASS")
endif()

# The Windows 95 assets path (tools/win95-assets.sh, FOREVER95_WIN95_ASSETS),
# held without Windows 95: an NE file of my own carrying the project's icons
# and a cursor is extracted and read back pixel for pixel.
add_test(NAME tools.ne_resources
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_ne_resources.py"
            "${CMAKE_SOURCE_DIR}/tools" "${CMAKE_SOURCE_DIR}/kernel/gfx")
set_tests_properties(tools.ne_resources PROPERTIES
    LABELS "host"
    PASS_REGULAR_EXPRESSION "ne_resources: PASS")

# The font converter's .FON path (ADR-144), held without Windows 95: a
# committed strike written into an NE file of my own is read back whole.
add_test(NAME tools.font_table
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_font_table.py"
            "${CMAKE_SOURCE_DIR}/tools" "${CMAKE_SOURCE_DIR}/kernel/gfx"
            "${CMAKE_SOURCE_DIR}/third_party")
set_tests_properties(tools.font_table PROPERTIES
    LABELS "host"
    PASS_REGULAR_EXPRESSION "font_table: PASS")

# The console window's glyphs (ADR-171): Spleen's through code page 437, and
# drawings of exactly the bytes Spleen lacks.
add_test(NAME tools.console_font
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_console_font.py"
            "${CMAKE_SOURCE_DIR}/tools" "${CMAKE_SOURCE_DIR}/programs"
            "${CMAKE_SOURCE_DIR}/third_party")
set_tests_properties(tools.console_font PROPERTIES
    LABELS "host"
    PASS_REGULAR_EXPRESSION "console_font: PASS")

# The about box's path (ADR-155), held without Windows 95: a template, a
# string table and a registry of my own come back as the include's words.
# The folder windows' menu help as SHELL.EXE's strings (tools/shell_helps.py):
# the shell's own words for every row, and Windows 95's from images of my own.
add_test(NAME tools.shell_helps
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_shell_helps.py"
            "${CMAKE_SOURCE_DIR}/tools" "${CMAKE_SOURCE_DIR}/programs/shell/helps.txt")
set_tests_properties(tools.shell_helps PROPERTIES
    LABELS "host"
    PASS_REGULAR_EXPRESSION "shell_helps: PASS")

add_test(NAME tools.shell32_about
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_shell32_about.py"
            "${CMAKE_SOURCE_DIR}/tools")
set_tests_properties(tools.shell32_about PROPERTIES
    LABELS "host"
    PASS_REGULAR_EXPRESSION "shell32_about: PASS")

# The shell's pictures for the assets build (tools/pe_resources.py), held
# without Windows 95: an icon group and an RLE4 bitmap of my own come back as
# an .ico and a plain .bmp.
add_test(NAME tools.pe_resources
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_pe_resources.py"
            "${CMAKE_SOURCE_DIR}/tools")
set_tests_properties(tools.pe_resources PROPERTIES
    LABELS "host"
    PASS_REGULAR_EXPRESSION "pe_resources: PASS")

# The registry's defaults (ADR-161), REGEDIT4 text turned into the table the
# kernel reads at boot: every kind of line, the escapes, the refusals, and
# the keys the probes read.
add_test(NAME tools.reg_defaults
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_reg_defaults.py"
            "${CMAKE_SOURCE_DIR}/tools" "${CMAKE_SOURCE_DIR}/kernel/win32/advapi32/defaults.reg")
set_tests_properties(tools.reg_defaults PROPERTIES
    LABELS "host"
    PASS_REGULAR_EXPRESSION "reg_defaults: PASS")

# Native components (ADR-176). The test kernel wants a program in every boot,
# so each takes the plain one, which none of these runs.
set(FOREVER95_COMPONENT_TEST_APP "${FOREVER95_PLAIN_APP}")

# One component, built beside the program and run until it waits for its
# first event: it said hello, it is ready, and its end leaves nothing behind.
forever95_add_qemu_test(
    NAME component.hello
    APP "${FOREVER95_COMPONENT_TEST_APP}"
    LIBRARIES "${FOREVER95_COMPONENT_HELLO}"
    LABELS "component"
    EXPECT
        "COMPONENT_OUT: hello.elf: hello from"
        "CHECK: component_ready PASS"
        "CHECK: component_space_destroyed PASS"
    REJECT
        "COMPONENT: hello.elf refused"
        "APP: fault"
        "USER_EXCEPTION:")

# A component reads a boot module by name (ADR-178): its size, its bytes up to
# its end and no further, nothing for a module the boot lacks, and the catalog
# unchanged; and bytes asked for into memory it does not have end it.
forever95_add_qemu_test(
    NAME component.module_read
    APP "${FOREVER95_COMPONENT_TEST_APP}"
    LIBRARIES "${FOREVER95_COMPONENT_MODREAD}" "${CMAKE_SOURCE_DIR}/components/tests/MODREAD.TXT"
    LABELS "component"
    EXPECT
        "COMPONENT_OUT: modread.elf: size 32"
        "COMPONENT_OUT: modread.elf: first 7 [Read fr]"
        "COMPONENT_OUT: modread.elf: last 5 [ end.]"
        "COMPONENT_OUT: modread.elf: at_end 0 past_end 0 missing none"
        "COMPONENT: modread.elf refused module bytes to 10000000"
        "CHECK: component_refused PASS"
        "CHECK: boot_objects_intact PASS"
        "CHECK: component_space_destroyed PASS"
    REJECT
        "still here"
        "APP: fault"
        "USER_EXCEPTION:")

# The RAM disk (ADR-180) serves blocks of the disk the boot carries: the
# image's pages where it keeps them and zeros where it does not, a sector
# written beside one it keeps, writes until its store of four pages is
# full, a write that would overfill it refused whole, and the requests it
# refuses. The disk is made at build time from tests/disks/blocks.txt.
forever95_add_qemu_test(
    NAME component.ramdisk
    APP "${FOREVER95_COMPONENT_TEST_APP}"
    SYSTEM ramdisk
    LIBRARIES "${FOREVER95_DISK_BLOCKS}"
    LABELS "component"
    EXPECT
        "COMPONENT_OUT: ramdisk: C.DSK: 8388608 sectors, "
        "COMPONENT_OUT: blkclient: info 0"
        "COMPONENT_OUT: blkclient: sectors 8388608"
        "COMPONENT_OUT: blkclient: mbr 0"
        "COMPONENT_OUT: blkclient: mbr_signature 1"
        "COMPONENT_OUT: blkclient: partition_type 12"
        "COMPONENT_OUT: blkclient: boot 0"
        "COMPONENT_OUT: blkclient: fat32 1"
        "COMPONENT_OUT: blkclient: fsinfo_lead 1"
        "COMPONENT_OUT: blkclient: far 0"
        "COMPONENT_OUT: blkclient: far_zero 1"
        "COMPONENT_OUT: blkclient: beside 0"
        "COMPONENT_OUT: blkclient: beside_read 0"
        "COMPONENT_OUT: blkclient: beside_fsinfo 1"
        "COMPONENT_OUT: blkclient: beside_kept 1"
        "COMPONENT_OUT: blkclient: far_write 0"
        "COMPONENT_OUT: blkclient: whole 0"
        "COMPONENT_OUT: blkclient: whole_read 0"
        "COMPONENT_OUT: blkclient: whole_kept 1"
        "COMPONENT_OUT: blkclient: refused 3"
        "COMPONENT_OUT: blkclient: refused_read 0"
        "COMPONENT_OUT: blkclient: refused_zero 1"
        "COMPONENT_OUT: blkclient: into_held 0"
        "COMPONENT_OUT: blkclient: far_read 0"
        "COMPONENT_OUT: blkclient: far_kept 1"
        "COMPONENT_OUT: blkclient: past_end 1"
        "COMPONENT_OUT: blkclient: none 2"
        "COMPONENT_OUT: blkclient: too_many 2"
        "COMPONENT_OUT: blkclient: unknown 2"
        "COMPONENT_OUT: blkclient: done"
        "CHECK: components_blocks PASS"
        "CHECK: boot_objects_intact PASS"
        "CHECK: components_released PASS"
        "CHECK: component_space_destroyed PASS"
    REJECT
        "is no disk image"
        "COMPONENT: ramdisk refused"
        "COMPONENT: blkclient refused"
        "APP: fault"
        "USER_EXCEPTION:")

# The kernel's end of a file system's request ring (ADR-178): a toy server
# offers C: and turns down a second offer of it; GetFileAttributesA asks it
# for names only it knows, however they are spelt, each request stamped with
# the date QEMU's clock gives; a drive nobody offered answers as before.
if(FOREVER95_CAN_BUILD_PE_FIXTURES)
    forever95_build_pe_fixture(
        NAME app_volume
        SOURCE app_volume.c
        DEF kernel32_volume.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_VOLUME_FIXTURE)

    forever95_add_qemu_test(
        NAME component.volume
        APP "${FOREVER95_APP_VOLUME_FIXTURE}"
        SYSTEM toyfs
        LABELS "component;win32"
        RTC 2026-10-31T13:05:09
        EXPECT
            "COMPONENT_OUT: toyfs: room 1"
            "COMPONENT_OUT: toyfs: offered 1"
            "COMPONENT_OUT: toyfs: again 0"
            "COMPONENT_OUT: toyfs: date 23903"
            "COMPONENT_OUT: toyfs: hour_minute 837"
            "COMPONENT_OUT: toyfs: hundredths_even 1"
            "COMPONENT_OUT: toyfs: answered 7"
            "CHECK: volume_offered PASS"
            "CHECK: volume_known PASS"
            "CHECK: volume_spellings PASS"
            "CHECK: volume_other_drive PASS"
            "CHECK: volume_stack_balance PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "out of order"
            "answered 8"
            "refused"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # A server that ends holding a request: the request fails, not ready,
    # the next one comes back too, and the volume and its region go once the
    # request is given back.
    forever95_add_qemu_test(
        NAME component.volume_dies
        APP "${FOREVER95_APP_VOLUME_FIXTURE}"
        ARGS "/dies"
        SYSTEM toyfs
        LABELS "component;win32"
        EXPECT
            "COMPONENT_OUT: toyfs: offered 1"
            "COMPONENT_OUT: toyfs: dying with a request unanswered"
            "COMPONENT: toyfs refused syscall 00000000"
            "CHECK: volume_offered PASS"
            "CHECK: volume_dies PASS"
            "CHECK: volume_stack_balance PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "still here"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # Ten threads ask at once, two more than the ring has slots, for names
    # the server holds until all eight slots are asked: the eight are answered
    # together, then the two that waited for a slot, each request in the
    # order it was asked.
    forever95_add_qemu_test(
        NAME component.volume_full
        APP "${FOREVER95_APP_VOLUME_FIXTURE}"
        ARGS "/full"
        SYSTEM toyfs
        LABELS "component;win32"
        EXPECT
            "COMPONENT_OUT: toyfs: full 8"
            "COMPONENT_OUT: toyfs: held answered 8"
            "COMPONENT_OUT: toyfs: answered 11"
            "CHECK: volume_offered PASS"
            "CHECK: volume_full PASS"
            "CHECK: volume_stack_balance PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "out of order"
            "answered 12"
            "refused"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # A list's component started again, with every component that calls it
    # (ADR-184): the program, named init, restarts a client alone, then the
    # server that client waits in a call to for good, since it ended; each
    # comes back ready, the region they share kept while one of them maps it
    # and taken anew when neither does.
    forever95_build_pe_fixture(
        NAME app_restart
        SOURCE app_restart.c
        DEF kernel32_restart.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_RESTART_FIXTURE)

    forever95_add_qemu_test(
        NAME component.restart
        APP "${FOREVER95_APP_RESTART_FIXTURE}"
        SYSTEM restart
        LABELS "component;win32"
        TIMEOUT 30
        EXPECT
            "COMPONENT_OUT: server: offered 1"
            "COMPONENT_OUT: client: found 0"
            "COMPONENT_OUT: client: answered 1"
            "COMPONENT_OUT: client: found 1"
            "COMPONENT_OUT: client: answered 2"
            "COMPONENT: server refused syscall"
            "COMPONENT: client failed ended before it was ready"
            "CHECK: volume_offered PASS"
            "CHECK: restart_alive PASS"
            "CHECK: restart_client PASS"
            "CHECK: restart_ended PASS"
            "CHECK: restart_server PASS"
            "CHECK: restart_unknown PASS"
            "CHECK: restart_stack_balance PASS"
            "CHECK: restart_told PASS"
            "CHECK: restart_unready PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "answered by a server that ended"
            "COMPONENT: server failed"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # C: from the disk the boot carries (ADR-178): the FAT server mounts it
    # through the RAM disk and offers it; what is there answers its
    # attributes under any case, what is not there the error its place
    # gives, and the 4 GiB volume's free space comes capped as Windows 95
    # OSR2 caps it, and uncapped by GetDiskFreeSpaceExA, with the roots they
    # refuse refused.
    forever95_build_pe_fixture(
        NAME app_fs_mount
        SOURCE app_fs_mount.c
        DEF kernel32_fs_mount.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_FS_MOUNT_FIXTURE)

    forever95_add_qemu_test(
        NAME fs.mount
        APP "${FOREVER95_APP_FS_MOUNT_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_MOUNT}"
        LABELS "component;win32"
        EXPECT
            "VOLUME: mounting C:"
            "COMPONENT_OUT: ramdisk: C.DSK: 8388608 sectors, "
            "COMPONENT_OUT: fat: C: mounted, 8 sectors a cluster"
            "COMPONENT: fat ready"
            "CHECK: volume_offered PASS"
            "CHECK: fs_mount_present PASS"
            "CHECK: fs_mount_missing PASS"
            "CHECK: fs_mount_free_space PASS"
            "CHECK: fs_mount_free_space_ex PASS"
            "CHECK: fs_mount_drive_types PASS"
            "CHECK: fs_mount_volume PASS"
            "CHECK: fs_mount_stack_balance PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "cannot be mounted"
            "refused"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # Programs started from their files on C: (ADR-200): KID.EXE in each
    # place a name is looked for, DKID.EXE with DISKLIB.DLL beside it alone,
    # DISKUSE.DLL in a directory of its own importing DISKLIB.DLL, a second
    # DISKLIB.DLL in C:\TWO, WINKID.EXE, a windowed program importing it too,
    # and a text file named as a program, on a disk of their own whose
    # manifest names the built fixtures by their full paths.
    forever95_build_pe_library(
        NAME DISKLIB.DLL
        SOURCE lib_disk.c
        EXPORTS lib_disk.def
        OUT_VARIABLE FOREVER95_DISKLIB_FIXTURE)
    forever95_build_pe_library(
        NAME DISKUSE.DLL
        SOURCE lib_disk_use.c
        EXPORTS lib_disk_use.def
        LIBRARIES lib_disk_diskuse.def
        IMAGE_BASE 0x11000000
        OUT_VARIABLE FOREVER95_DISKUSE_FIXTURE)
    forever95_build_pe_fixture(
        NAME app_disk_kid
        SOURCE app_disk_kid.c
        DEF kernel32_disk_kid.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_DISK_KID_FIXTURE)
    forever95_build_pe_fixture(
        NAME app_disk_dkid
        SOURCE app_disk_dkid.c
        DEF kernel32_disk_dkid.def
        LIBRARIES lib_disk_dkid.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_DISK_DKID_FIXTURE)
    forever95_build_pe_fixture(
        NAME app_disk_winkid
        SOURCE app_disk_winkid.c
        DEF kernel32_disk_winkid.def
        LIBRARIES lib_disk_winkid.def
        PROFILE minimal
        GUI
        OUT_VARIABLE FOREVER95_APP_DISK_WINKID_FIXTURE)
    forever95_build_pe_fixture(
        NAME app_disk_programs
        SOURCE app_disk_programs.c
        DEF kernel32_disk_programs.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_DISK_PROGRAMS_FIXTURE)

    set(kid "${FOREVER95_APP_DISK_KID_FIXTURE}")
    set(programs_manifest "${CMAKE_CURRENT_BINARY_DIR}/disks/programs.txt")
    file(WRITE "${programs_manifest}"
         "dir PROG\n"
         "file PROG\\KID.EXE ${kid}\n"
         "file PROG\\DKID.EXE ${FOREVER95_APP_DISK_DKID_FIXTURE}\n"
         "file PROG\\DISKLIB.DLL ${FOREVER95_DISKLIB_FIXTURE}\n"
         "file PROG\\TEXT.EXE ${CMAKE_CURRENT_SOURCE_DIR}/disks/programs_text.txt\n"
         "file PROG\\WINKID.EXE ${FOREVER95_APP_DISK_WINKID_FIXTURE}\n"
         "dir TWO\n"
         "file TWO\\DISKLIB.DLL ${FOREVER95_DISKLIB_FIXTURE}\n"
         "dir USE\n"
         "file USE\\DISKUSE.DLL ${FOREVER95_DISKUSE_FIXTURE}\n"
         "file ROOTKID.EXE ${kid}\n"
         "dir CWD\n"
         "file CWD\\CWDKID.EXE ${kid}\n"
         "dir WINDOWS\n"
         "dir WINDOWS\\SYSTEM\n"
         "file WINDOWS\\SYSTEM\\SYSKID.EXE ${kid}\n"
         "file WINDOWS\\WINKID.EXE ${kid}\n"
         "dir PATHDIR\n"
         "file PATHDIR\\PATHKID.EXE ${kid}\n")
    forever95_build_disk(
        NAME programs
        MANIFEST "${programs_manifest}"
        FILES "${kid}" "${FOREVER95_APP_DISK_DKID_FIXTURE}" "${FOREVER95_DISKLIB_FIXTURE}"
              "${FOREVER95_DISKUSE_FIXTURE}" "${FOREVER95_APP_DISK_WINKID_FIXTURE}"
              "${CMAKE_CURRENT_SOURCE_DIR}/disks/programs_text.txt"
        OUT_VARIABLE FOREVER95_DISK_PROGRAMS)

    forever95_add_qemu_test(
        NAME k32.disk_programs
        ALSO_CPU 486
        APP "${FOREVER95_APP_DISK_PROGRAMS_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_PROGRAMS}"
        LABELS "component;win32;process"
        EXPECT
            "COMPONENT: fat ready"
            "CHECK: volume_offered PASS"
            "CHECK: diskprog_full PASS"
            "CHECK: diskprog_relative PASS"
            "CHECK: diskprog_search PASS"
            "CHECK: diskprog_application_name PASS"
            "CHECK: diskprog_library PASS"
            "CHECK: diskprog_refused PASS"
            "CHECK: diskprog_windows PASS"
            "CHECK: diskprog_busy PASS"
            "CHECK: diskprog_stack_balance PASS"
            "CHECK: diskprog_load_library PASS"
            "CHECK: diskprog_load_imports PASS"
            "CHECK: diskprog_handle_path PASS"
            "CHECK: diskprog_same_path PASS"
            "LOADED: C:\\PROG\\KID.EXE"
            "LOADED: C:\\PROG\\DISKLIB.DLL"
            "LOADED: C:\\USE\\DISKUSE.DLL"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # ADR-290: our VERSION.DLL's VerFindFileA over a disk with a program
    # running from it, as W2's Q102VER measured Windows 95's, and the
    # languages' names VerLanguageNameA gives.
    forever95_build_pe_fixture(
        NAME app_version_find
        SOURCE app_version_find.c
        DEF kernel32_version_find.def
        LIBRARIES version_version_find.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_VERSION_FIND_FIXTURE)

    set(version_find_manifest "${CMAKE_CURRENT_BINARY_DIR}/disks/version_find.txt")
    file(WRITE "${version_find_manifest}"
         "dir APP\n"
         "dir RUN\n"
         "file RUN\\KID.EXE ${kid}\n"
         "dir WINDOWS\n"
         "file WINDOWS\\VERFIND.INI ${CMAKE_CURRENT_SOURCE_DIR}/disks/programs_text.txt\n"
         "dir WINDOWS\\SYSTEM\n"
         "file WINDOWS\\SYSTEM\\VERSION.DLL ${FOREVER95_VERSION_LIBRARY}\n")
    forever95_build_disk(
        NAME version_find
        MANIFEST "${version_find_manifest}"
        FILES "${kid}" "${CMAKE_CURRENT_SOURCE_DIR}/disks/programs_text.txt"
              "${FOREVER95_VERSION_LIBRARY}"
        OUT_VARIABLE FOREVER95_DISK_VERSION_FIND)

    forever95_add_qemu_test(
        NAME dll.version_find
        APP "${FOREVER95_APP_VERSION_FIND_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_VERSION_FIND}" "${FOREVER95_VERSION_LIBRARY}"
        LABELS "component;dll;win32"
        EXPECT
            "COMPONENT: fat ready"
            "CHECK: volume_offered PASS"
            "CHECK: version_find_places PASS"
            "CHECK: version_find_small PASS"
            "CHECK: version_find_in_use PASS"
            "CHECK: version_find_names PASS"
            "CHECK: version_find_install PASS"
            "DLL_STUB: VERSION!VerInstallFileA"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PE_ERROR:"
            "APP: fault"
            "PANIC:")

    # ADR-269: LoadLibraryA of a 16-bit module answers as Windows 95's does
    # (W1 Q101CH32), an NE library or program 31 and an NE library as data 11,
    # from C: and from the boot's modules alike; a DOS program stays 193.
    forever95_build_pe_fixture(
        NAME app_foreign_library
        SOURCE app_foreign_library.c
        DEF kernel32_foreign_library.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_FOREIGN_LIBRARY_FIXTURE)

    # The NE library again, under a name C: does not hold, for the boot's modules.
    add_custom_command(
        OUTPUT "${FOREVER95_FOREIGN_DIR}/NEBOOT.DLL"
        COMMAND ${CMAKE_COMMAND} -E copy "${FOREVER95_FOREIGN_DIR}/NEDLL.DLL"
                "${FOREVER95_FOREIGN_DIR}/NEBOOT.DLL"
        DEPENDS "${FOREVER95_FOREIGN_DIR}/NEDLL.DLL"
        VERBATIM)
    add_custom_target(foreign_boot_library ALL DEPENDS "${FOREVER95_FOREIGN_DIR}/NEBOOT.DLL")

    forever95_add_qemu_test(
        NAME k32.foreign_library
        ALSO_CPU 486
        APP "${FOREVER95_APP_FOREIGN_LIBRARY_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_FOREIGN}" "${FOREVER95_FOREIGN_DIR}/NEBOOT.DLL"
        LABELS "component;win32;dll"
        EXPECT
            "COMPONENT: fat ready"
            "CHECK: volume_offered PASS"
            "APP: entered"
            "CHECK: ne_library PASS"
            "CHECK: ne_library_data PASS"
            "CHECK: ne_program PASS"
            "CHECK: dos_program PASS"
            "CHECK: catalog PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # ADR-269: a DOS program on C: started with CreateProcessA runs in the DOS
    # host, here a stand-in that reads its program from its own arena,
    # read-only, and compares it with the file: a .COM with a 600-byte command
    # line, an MZ program and an LE one's stub, each in a console of its own
    # titled after it. Toolhelp shows the program's path while it runs, and
    # its file is not held.
    forever95_build_pe_fixture(
        NAME doshost
        SOURCE app_doshost.c
        DEF kernel32_doshost.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_DOSHOST_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_foreign_drive
        SOURCE app_foreign_drive.c
        DEF kernel32_foreign_drive.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_FOREIGN_DRIVE_FIXTURE)

    forever95_build_pe_fixture(
        NAME app_foreign_no_host
        SOURCE app_foreign_drive.c
        DEF kernel32_foreign_no_host.def
        PROFILE minimal
        DEFINES NO_HOST=1
        OUT_VARIABLE FOREVER95_APP_FOREIGN_NO_HOST_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.foreign_drive
        ALSO_CPU 486
        APP "${FOREVER95_APP_FOREIGN_DRIVE_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_FOREIGN}" "${FOREVER95_DOSHOST_FIXTURE}"
        LABELS "component;win32;process"
        EXPECT
            "COMPONENT: fat ready"
            "CHECK: volume_offered PASS"
            "APP: entered"
            "LOADED: C:\\FOREIGN\\HELLO.COM"
            "LOADED: C:\\FOREIGN\\HELLO.EXE"
            "LOADED: C:\\FOREIGN\\LE.EXE"
            "CHECK: com PASS"
            "CHECK: mz PASS"
            "CHECK: le PASS"
            "CHECK: seen PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # ADR-269: a 16-bit Windows program on C: runs in the Win16 host, here the
    # same stand-in as W16HOST.EXE, in a kernel with windows: its program
    # compared with the file, its path in Toolhelp, and its file held while it
    # runs, as Windows 95 holds a 16-bit task's (W2 Q102RUNF). In a kernel
    # with no window system it answers 193, a host there or not.
    forever95_build_pe_fixture(
        NAME w16host
        SOURCE app_doshost.c
        DEF kernel32_doshost.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_W16HOST_FIXTURE)

    if(FOREVER95_GUI)
        # And ShellExecuteA runs a .COM as it runs an .EXE, in the DOS host.
        forever95_build_pe_fixture(
            NAME app_foreign_ne
            SOURCE app_foreign_drive.c
            DEF kernel32_foreign_ne.def
            LIBRARIES shell32_foreign_ne.def
            PROFILE minimal
            DEFINES NE_CASE=1
            OUT_VARIABLE FOREVER95_APP_FOREIGN_NE_FIXTURE)

        forever95_add_qemu_test(
            NAME gui.foreign_ne
            APP "${FOREVER95_APP_FOREIGN_NE_FIXTURE}"
            SYSTEM c_drive
            LIBRARIES "${FOREVER95_DISK_FOREIGN}" "${FOREVER95_W16HOST_FIXTURE}"
                      "${FOREVER95_DOSHOST_FIXTURE}"
            LABELS "component;win32;process;gui"
            EXPECT
                "CHECK: volume_offered PASS"
                "APP: entered"
                "LOADED: C:\\FOREIGN\\HELLO16.EXE"
                "LOADED: C:\\FOREIGN\\HELLO.COM"
                "CHECK: ne PASS"
                "CHECK: shell_com PASS"
                "CHECK: ne_tail PASS"
                "CHECK: space_destroyed PASS"
                "CHECK: volumes_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP: fault"
                "USER_EXCEPTION:"
                "PANIC:")
    else()
        forever95_build_pe_fixture(
            NAME app_foreign_ne_serial
            SOURCE app_foreign_drive.c
            DEF kernel32_foreign_no_host.def
            PROFILE minimal
            DEFINES NO_HOST=2
            OUT_VARIABLE FOREVER95_APP_FOREIGN_NE_SERIAL_FIXTURE)

        forever95_add_qemu_test(
            NAME k32.foreign_ne_serial
            SUITE k32.foreign_no_host
            APP "${FOREVER95_APP_FOREIGN_NE_SERIAL_FIXTURE}"
            SYSTEM c_drive
            LIBRARIES "${FOREVER95_DISK_FOREIGN}" "${FOREVER95_W16HOST_FIXTURE}"
            LABELS "component;win32;process"
            EXPECT
                "CHECK: volume_offered PASS"
                "APP: entered"
                "CHECK: no_host PASS"
                "CHECK: space_destroyed PASS"
                "TEST_RESULT: PASS"
            REJECT
                "LOADED:"
                "APP: fault"
                "USER_EXCEPTION:"
                "PANIC:")
    endif()

    # ADR-269: a DOS program of the boot's modules runs in the DOS host as one
    # on a drive does, shown under its own path; with no drive, the host has
    # no file to compare its program with.
    forever95_build_pe_fixture(
        NAME app_foreign_catalog
        SOURCE app_foreign_drive.c
        DEF kernel32_foreign_catalog.def
        PROFILE minimal
        DEFINES CATALOG=1
        OUT_VARIABLE FOREVER95_APP_FOREIGN_CATALOG_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.foreign_catalog
        APP "${FOREVER95_APP_FOREIGN_CATALOG_FIXTURE}"
        LIBRARIES "${FOREVER95_DOSHOST_FIXTURE}" "${FOREVER95_FOREIGN_DIR}/HELLO.COM"
        LABELS "win32;process"
        EXPECT
            "APP: entered"
            "CHECK: catalog PASS"
            "CHECK: space_destroyed PASS"
            "TEST_RESULT: PASS"
        REJECT
            "LOADED:"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # ADR-269: the runtime kernel boots a .COM, its program named APP.EXE and
    # with no MZ, in the DOS host beside it: 573 is the host's .COM kind and
    # every check it can make without the program's file on a drive.
    forever95_add_runtime_test(
        NAME run.foreign_com
        APP "${FOREVER95_FOREIGN_DIR}/HELLO.COM"
        LIBRARIES "${FOREVER95_DOSHOST_FIXTURE}"
        LABELS "runtime;process;win32"
        EXPECT
            "APP: entered"
            "RUN: exited"
            "APP_EXIT: 573"
            "RUN: done"
        REJECT
            "PE_ERROR:"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    # ADR-273, M0: the DOS hello world, booted as the program with the real
    # DOS host among the modules, in every tree; HELLO.COM is the program
    # Windows 95 ran in W1, and ends with 7, HELLO.EXE with 8.
    foreach(program com exe)
        string(TOUPPER "${program}" extension)
        if(program STREQUAL "com")
            set(code 7)
        else()
            set(code 8)
        endif()
        forever95_add_runtime_test(
            NAME run.dos_hello_${program}
            ALSO_CPU 486
            APP "${FOREVER95_DOS_DIR}/HELLO.${extension}"
            LIBRARIES "${FOREVER95_DOSHOST_PROGRAM}"
            LABELS "runtime;process;win32"
            EXPECT
                "APP: entered"
                "APP_STDOUT: Hello, world!"
                "RUN: exited"
                "APP_EXIT: ${code}"
                "RUN: done"
            REJECT
                "DLL_STUB:"
                "PE_ERROR:"
                "PANIC:"
                "CPU_EXCEPTION:"
                "USER_EXCEPTION:")
    endforeach()

    # ADR-273: a program's own vectors, entered as the processor enters
    # them, one chaining to the host's for a function not built; and a fault
    # with DOS's own vector, which ends the program.
    forever95_add_runtime_test(
        NAME run.dos_vectors
        APP "${FOREVER95_DOS_DIR}/VECTORS.COM"
        LIBRARIES "${FOREVER95_DOSHOST_PROGRAM}"
        LABELS "runtime;process;win32"
        EXPECT
            "APP: entered"
            "DLL_STUB: DOS!INT21.26"
            "RUN: exited"
            "APP_EXIT: 63"
            "RUN: done"
        REJECT
            "DLL_STUB: DOS!PORT"
            "PANIC:"
            "CPU_EXCEPTION:"
            "USER_EXCEPTION:")

    # ADR-307, D1DIV on Windows 95: a divide error that DOS's own handler
    # meets ends the program with Windows 95's words, and no exception.
    forever95_add_runtime_test(
        NAME run.dos_fault
        APP "${FOREVER95_DOS_DIR}/FAULT.COM"
        LIBRARIES "${FOREVER95_DOSHOST_PROGRAM}"
        LABELS "runtime;process;win32"
        EXPECT
            "APP: entered"
            "APP_STDOUT: Your program caused a divide overflow error."
            "APP_STDOUT: If the problem persists, contact your program vendor."
            "APP_EXIT: 0"
            "RUN: exited"
            "RUN: done"
        REJECT
            "USER_EXCEPTION:"
            "DLL_STUB:"
            "PANIC:"
            "CPU_EXCEPTION:")

    # D1MEM, held to what Windows 95's DOS box answered it in D1: the arena
    # chain from the program's own block on, the three fits, the joins only
    # 48h's and 4Ah's walks make, the resize that fails at its largest size,
    # errors 7, 8 and 9, no upper memory; and two holes kept apart, which D1
    # did not try, where best fit and first fit part.
    if(FOREVER95_CAN_BUILD_NE_FIXTURES)
        forever95_add_runtime_test(
            NAME run.dos_memory
            APP "${dos_d1mem_program}"
            LIBRARIES "${FOREVER95_DOSHOST_PROGRAM}"
            LABELS "runtime;process;win32"
            STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/dos/expect/D1MEM.txt"
            EXPECT
                "APP: entered"
                "RUN: exited"
                "APP_EXIT: 0"
                "RUN: done"
            REJECT
                "DLL_STUB:"
                "PE_ERROR:"
                "PANIC:"
                "CPU_EXCEPTION:"
                "USER_EXCEPTION:")

        # D1ENV and D1ENTC, held to how Windows 95's DOS box started them in
        # D1: the registers EXEC leaves, the PSP, the tail, the environment
        # ending in CMDLINE=, the program's name in its arena, the versions.
        # The registers' 32-bit halves, which Windows 95 left as the program
        # before it had them, are not shown: these are 0.
        foreach(program env entc)
            string(TOUPPER "D1${program}" name)
            forever95_add_runtime_test(
                NAME run.dos_start_${program}
                APP "${dos_d1${program}_program}"
                ARGS "a b c"
                LIBRARIES "${FOREVER95_DOSHOST_PROGRAM}"
                LABELS "runtime;process;win32"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/dos/expect/${name}.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 0"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")
        endforeach()

        # D1BIOS, D1TMR and D1VID, held to Windows 95's DOS box in D1: the data area,
        # INT 11h, 12h, 15h and 1Ah, the ROM's bytes, the flags, the ports, HLT
        # waiting for the next tick, a tick lost to CLI and none between STI
        # and CLI; the timer's rate, its counts, and a quarter count's four
        # interrupts a tick, with tolerances for a second's timing; INT 10h's
        # text services and the VGA's ports, read back from video memory.
        foreach(program bios tmr vid)
            string(TOUPPER "D1${program}" name)
            forever95_add_runtime_test(
                NAME run.dos_${program}
                APP "${dos_d1${program}_program}"
                LIBRARIES "${FOREVER95_DOSHOST_PROGRAM}"
                LABELS "runtime;process;win32"
                TIMEOUT 60
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/dos/expect/${name}.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 0"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")
        endforeach()
    endif()

    if(FOREVER95_GUI)
        # ADR-278: 16-bit Windows programs booted as the program, the real
        # Win16 host among the modules. The kernel's own NE file (no imports,
        # a raw INT 21h's 4Ch with 5) runs as it is.
        forever95_add_runtime_test(
            NAME run.w16_minimal
            APP "${FOREVER95_FOREIGN_DIR}/HELLO16.EXE"
            LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
            LABELS "runtime;process;win32;win16"
            EXPECT
                "APP: entered"
                "RUN: exited"
                "APP_EXIT: 5"
                "RUN: done"
            REJECT
                "DLL_STUB:"
                "PE_ERROR:"
                "PANIC:"
                "CPU_EXCEPTION:"
                "USER_EXCEPTION:")

        if(FOREVER95_CAN_BUILD_NE_FIXTURES)
            forever95_build_ne_fixture(NAME W16STUB SOURCES stub.c OUT_VARIABLE w16_stub_program)
            forever95_build_ne_fixture(
                NAME W16IOPL SOURCES iopl.c instr.asm OUT_VARIABLE w16_iopl_program)
            forever95_build_ne_fixture(NAME W16FAULT SOURCES fault.c OUT_VARIABLE w16_fault_program)
            forever95_build_ne_fixture(NAME W16TASK SOURCES task.c OUT_VARIABLE w16_task_program)
            forever95_build_ne_fixture(
                NAME W16VERS SOURCES vers.c consts.asm OUT_VARIABLE w16_vers_program)
            forever95_build_ne_fixture(
                NAME W16GMEM SOURCES gmem.c limits.asm OUT_VARIABLE w16_gmem_program)
            forever95_build_ne_fixture(
                NAME W16LMEM SOURCES lmem.c lheap.asm OUT_VARIABLE w16_lmem_program)
            forever95_build_ne_fixture(NAME W16DOS SOURCES dosfns.c OUT_VARIABLE w16_dos_program)
            forever95_build_ne_fixture(NAME W16STR SOURCES strings.c OUT_VARIABLE w16_str_program)
            forever95_build_ne_fixture(NAME W16CATCH SOURCES catch.c OUT_VARIABLE w16_catch_program)
            forever95_build_ne_fixture(NAME W16SEL SOURCES sel.c rights.asm OUT_VARIABLE w16_sel_program)
            forever95_build_ne_fixture(NAME W16USER SOURCES user.c OUT_VARIABLE w16_user_program)
            forever95_build_ne_fixture(
                NAME W16STRS SOURCES strs.c strs.rc OUT_VARIABLE w16_strs_program)
            forever95_build_ne_fixture(NAME W16WIN SOURCES window.c OUT_VARIABLE w16_window_program)
            forever95_build_ne_fixture(NAME W16GEO SOURCES geometry.c OUT_VARIABLE w16_geometry_program)
            forever95_build_ne_fixture(NAME W16TIMER SOURCES timer.c OUT_VARIABLE w16_timer_program)
            forever95_build_ne_fixture(NAME W16GDI SOURCES gdi.c OUT_VARIABLE w16_gdi_program)
            forever95_build_ne_fixture(NAME W16PAINT SOURCES paint.c OUT_VARIABLE w16_paint_program)
            forever95_build_ne_fixture(
                NAME W16RES SOURCES res.c res.rc res.icon res.cursor res.bitmap
                OUT_VARIABLE w16_res_program)
            forever95_build_ne_fixture(
                NAME W16DLG SOURCES dlg.c dlgjunk.asm dlg.rc res.icon OUT_VARIABLE w16_dlg_program)
            forever95_build_ne_fixture(NAME W16MORE SOURCES more.c OUT_VARIABLE w16_more_program)
            forever95_build_ne_fixture(NAME W16BCAST SOURCES bcast.c OUT_VARIABLE w16_bcast_program)
            forever95_build_ne_fixture(NAME W16MSG SOURCES msg.c OUT_VARIABLE w16_msg_program)
            forever95_build_pe_fixture(
                NAME app_w16_msg32
                SOURCE app_w16_msg32.c
                DEF kernel32_w16_msg32.def
                LIBRARIES user32_w16_msg32.def
                PROFILE minimal
                OUT_VARIABLE FOREVER95_APP_W16_MSG32_FIXTURE)
            forever95_build_ne_fixture(
                NAME W16DEMOT SOURCES demo.c demotest.c demo.rc demo.icon
                OUT_VARIABLE w16_demot_program)
            forever95_build_ne_fixture(NAME W16FMT SOURCES format.c OUT_VARIABLE w16_fmt_program)
            forever95_build_ne_fixture(NAME W16FATAL SOURCES fatal.c OUT_VARIABLE w16_fatal_program)
            forever95_build_ne_fixture(NAME W16FILE SOURCES files16.c OUT_VARIABLE w16_file_program)
            forever95_build_ne_fixture(
                NAME W16DLL LIBRARY SOURCES library.c HEAP 1024 OUT_VARIABLE w16_dll_library)
            forever95_build_ne_fixture(
                NAME W16LIB LIBRARY SOURCES library.c HEAP 1024 OUT_VARIABLE w16_lib_library)
            forever95_build_ne_fixture(
                NAME W16USE SOURCES use.c IMPORTS W16ADD W16DLL OUT_VARIABLE w16_use_program)
            forever95_build_ne_fixture(NAME W16EXEC SOURCES exec.c OUT_VARIABLE w16_exec_program)
            forever95_build_ne_fixture(NAME W16CHILD SOURCES child.c OUT_VARIABLE w16_child_program)
            forever95_build_ne_fixture(NAME W16NEST SOURCES nest.c OUT_VARIABLE w16_nest_program)
            forever95_build_ne_fixture(
                NAME W16PROC SOURCES proc.c procax.asm OUT_VARIABLE w16_proc_program)
            forever95_build_ne_fixture(
                NAME W16NESTL LIBRARY SOURCES nestlib.c HEAP 1024 OUT_VARIABLE w16_nestl_library)
            forever95_build_ne_fixture(NAME W16WEP SOURCES wep.c OUT_VARIABLE w16_wep_program)
            forever95_build_ne_fixture(
                NAME W16WEPL LIBRARY SOURCES weplib.c HEAP 1024 OUT_VARIABLE w16_wepl_library)

            forever95_build_pe_fixture(
                NAME app_w16_wait
                SOURCE app_w16_wait.c
                DEF kernel32_w16_wait.def
                PROFILE minimal
                OUT_VARIABLE FOREVER95_APP_W16_WAIT_FIXTURE)

            # ADR-278: the w16 disk, the hosts in C:\WINDOWS\SYSTEM and the 16-bit
            # test programs in C:\W16 with their data, run from there by the
            # runner (gui.w16_run), which takes their command, directory and
            # code from STDIN.TXT.
            set(w16_disk_manifest "${CMAKE_CURRENT_BINARY_DIR}/disks/w16.txt")
            file(CONFIGURE OUTPUT "${w16_disk_manifest}"
                CONTENT "dir WINDOWS\ndir WINDOWS\\SYSTEM\nfile WINDOWS\\SYSTEM\\W16HOST.EXE ${FOREVER95_W16HOST_PROGRAM}\nfile WINDOWS\\SYSTEM\\DOSHOST.EXE ${FOREVER95_DOSHOST_PROGRAM}\ndir W16\nfile W16\\W16DOS.EXE ${w16_dos_program}\nfile W16\\W16FILE.EXE ${w16_file_program}\nfile W16\\W16USE.EXE ${w16_use_program}\nfile W16\\W16DLL.DLL ${w16_dll_library}\nfile W16\\W16LIB.DLL ${w16_lib_library}\nfile W16\\W16EXEC.EXE ${w16_exec_program}\nfile W16\\W16CHILD.EXE ${w16_child_program}\nfile W16\\W16NEST.EXE ${w16_nest_program}\nfile W16\\W16NESTL.DLL ${w16_nestl_library}\nfile W16\\W16PROC.EXE ${w16_proc_program}\nfile W16\\WAIT32.EXE ${FOREVER95_APP_W16_WAIT_FIXTURE}\nfile W16\\W16MSG.EXE ${w16_msg_program}\nfile W16\\MSG32.EXE ${FOREVER95_APP_W16_MSG32_FIXTURE}\nfile W16\\W16WEP.EXE ${w16_wep_program}\nfile W16\\W16WEPL.DLL ${w16_wepl_library}\ndir W16\\DATA\nfile W16\\DATA\\EXIST.TXT ${CMAKE_CURRENT_SOURCE_DIR}/w16/data/EXIST.TXT\nfile W16\\DATA\\T.INI ${CMAKE_CURRENT_SOURCE_DIR}/w16/data/T.INI\ndir W16\\OUT\n"
                @ONLY)
            forever95_build_disk(
                NAME w16
                MANIFEST "${w16_disk_manifest}"
                FILES "${FOREVER95_W16HOST_PROGRAM}" "${FOREVER95_DOSHOST_PROGRAM}"
                      "${w16_dos_program}" "${w16_file_program}" "${w16_use_program}"
                      "${w16_dll_library}" "${w16_lib_library}" "${w16_exec_program}"
                      "${w16_child_program}" "${FOREVER95_APP_W16_WAIT_FIXTURE}"
                      "${w16_nest_program}" "${w16_nestl_library}" "${w16_proc_program}"
                      "${w16_msg_program}" "${FOREVER95_APP_W16_MSG32_FIXTURE}"
                      "${w16_wep_program}" "${w16_wepl_library}"
                      "${CMAKE_CURRENT_SOURCE_DIR}/w16/data/EXIST.TXT"
                      "${CMAKE_CURRENT_SOURCE_DIR}/w16/data/T.INI"
                OUT_VARIABLE FOREVER95_DISK_W16)
            forever95_build_pe_fixture(
                NAME app_w16_run
                SOURCE app_w16_run.c
                DEF kernel32_w16_run.def
                PROFILE minimal
                OUT_VARIABLE FOREVER95_APP_W16_RUN_FIXTURE)
            forever95_build_pe_fixture(
                NAME app_w16_watch
                SOURCE app_w16_watch.c
                DEF kernel32_w16_watch.def
                LIBRARIES user32_w16_watch.def
                PROFILE minimal
                OUT_VARIABLE FOREVER95_APP_W16_WATCH_FIXTURE)
            forever95_build_pe_fixture(
                NAME app_w16_isdel
                SOURCE app_w16_isdel.c
                DEF kernel32_w16_isdel.def
                LIBRARIES user32_w16_isdel.def
                PROFILE minimal
                OUT_VARIABLE FOREVER95_APP_W16_ISDEL_FIXTURE)

            # W1's Q101EXEC from C:\W16: WinExec of a 16-bit child, its path and
            # its usage over its life, of a 32-bit child, and its errors.
            forever95_add_qemu_test(
                NAME gui.w16_exec
                SUITE gui.w16_run
                APP "${FOREVER95_APP_W16_RUN_FIXTURE}"
                SYSTEM c_drive
                LIBRARIES "${FOREVER95_DISK_W16}"
                INPUT "${CMAKE_CURRENT_SOURCE_DIR}/w16/run/exec.txt"
                LABELS "component;win32;process;gui;win16"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16EXEC.txt"
                EXPECT
                    "CHECK: volume_offered PASS"
                    "LOADED: C:\\W16\\W16CHILD.EXE"
                    "CHECK: w16_started PASS"
                    "CHECK: w16_ended PASS"
                    "CHECK: w16_code PASS"
                    "CHECK: space_destroyed PASS"
                    "CHECK: volumes_released PASS"
                    "TEST_RESULT: PASS"
                REJECT
                    "DLL_STUB:"
                    "APP: fault"
                    "USER_EXCEPTION:"
                    "PANIC:")

            # ADR-278: a program's 16-bit libraries from C:\W16, one imported and
            # one loaded, freed and ended with its WEP.
            forever95_add_qemu_test(
                NAME gui.w16_dll
                SUITE gui.w16_run
                APP "${FOREVER95_APP_W16_RUN_FIXTURE}"
                SYSTEM c_drive
                LIBRARIES "${FOREVER95_DISK_W16}"
                INPUT "${CMAKE_CURRENT_SOURCE_DIR}/w16/run/use.txt"
                LABELS "component;win32;process;gui;win16"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16USE.txt"
                EXPECT
                    "CHECK: volume_offered PASS"
                    "LOADED: C:\\W16\\W16USE.EXE"
                    "CHECK: w16_started PASS"
                    "CHECK: w16_ended PASS"
                    "CHECK: w16_code PASS"
                    "CHECK: space_destroyed PASS"
                    "CHECK: volumes_released PASS"
                    "TEST_RESULT: PASS"
                REJECT
                    "DLL_STUB:"
                    "APP: fault"
                    "USER_EXCEPTION:"
                    "PANIC:")

            # A library whose entry calls an entry the host has not built ends
            # the task inside LoadLibrary, at that entry, with the host's 104h.
            forever95_add_qemu_test(
                NAME gui.w16_nest
                SUITE gui.w16_run
                APP "${FOREVER95_APP_W16_RUN_FIXTURE}"
                SYSTEM c_drive
                LIBRARIES "${FOREVER95_DISK_W16}"
                INPUT "${CMAKE_CURRENT_SOURCE_DIR}/w16/run/nest.txt"
                LABELS "component;win32;process;gui;win16"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16NEST.txt"
                EXPECT
                    "CHECK: volume_offered PASS"
                    "LOADED: C:\\W16\\W16NEST.EXE"
                    "DLL_STUB: USER!OPENCOMM"
                    "CHECK: w16_started PASS"
                    "CHECK: w16_ended PASS"
                    "CHECK: w16_code PASS"
                    "CHECK: space_destroyed PASS"
                    "CHECK: volumes_released PASS"
                    "TEST_RESULT: PASS"
                REJECT
                    "W16NEST:after"
                    "APP: fault"
                    "USER_EXCEPTION:"
                    "PANIC:")

            # A library whose WEP stops (W16WEPL.DLL: its WEP writes a line, then
            # calls USER's OpenComm, unbuilt): at the task's end the stop inside
            # the WEP ends the task there with the host's 104h, the WEPs not
            # started again.
            forever95_add_qemu_test(
                NAME gui.w16_wep
                SUITE gui.w16_run
                APP "${FOREVER95_APP_W16_RUN_FIXTURE}"
                SYSTEM c_drive
                LIBRARIES "${FOREVER95_DISK_W16}"
                INPUT "${CMAKE_CURRENT_SOURCE_DIR}/w16/run/wep.txt"
                LABELS "component;win32;process;gui;win16"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16WEP.txt"
                EXPECT
                    "CHECK: volume_offered PASS"
                    "LOADED: C:\\W16\\W16WEP.EXE"
                    "DLL_STUB: USER!OPENCOMM"
                    "CHECK: w16_started PASS"
                    "CHECK: w16_ended PASS"
                    "CHECK: w16_code PASS"
                    "CHECK: space_destroyed PASS"
                    "CHECK: volumes_released PASS"
                    "TEST_RESULT: PASS"
                REJECT
                    "W16HOST!NESTING"
                    "APP: fault"
                    "USER_EXCEPTION:"
                    "PANIC:")

            # MakeProcInstance's thunks: a program's procedure given its DGROUP in
            # AX, a freed thunk made again, a library's procedure answered as it is.
            forever95_add_qemu_test(
                NAME gui.w16_proc
                SUITE gui.w16_run
                APP "${FOREVER95_APP_W16_RUN_FIXTURE}"
                SYSTEM c_drive
                LIBRARIES "${FOREVER95_DISK_W16}"
                INPUT "${CMAKE_CURRENT_SOURCE_DIR}/w16/run/proc.txt"
                LABELS "component;win32;process;gui;win16"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16PROC.txt"
                EXPECT
                    "CHECK: volume_offered PASS"
                    "LOADED: C:\\W16\\W16PROC.EXE"
                    "CHECK: w16_started PASS"
                    "CHECK: w16_ended PASS"
                    "CHECK: w16_code PASS"
                    "CHECK: space_destroyed PASS"
                    "CHECK: volumes_released PASS"
                    "TEST_RESULT: PASS"
                REJECT
                    "DLL_STUB:"
                    "APP: fault"
                    "USER_EXCEPTION:"
                    "PANIC:")

            # W1's Q101FILE from C:\W16: OpenFile's searches and OFSTRUCT, the _l
            # and _h calls, the drives' kinds, Windows' directories, profiles.
            forever95_add_qemu_test(
                NAME gui.w16_file
                SUITE gui.w16_run
                APP "${FOREVER95_APP_W16_RUN_FIXTURE}"
                SYSTEM c_drive
                LIBRARIES "${FOREVER95_DISK_W16}"
                INPUT "${CMAKE_CURRENT_SOURCE_DIR}/w16/run/file.txt"
                LABELS "component;win32;process;gui;win16"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16FILE.txt"
                EXPECT
                    "CHECK: volume_offered PASS"
                    "LOADED: C:\\W16\\W16FILE.EXE"
                    "CHECK: w16_started PASS"
                    "CHECK: w16_ended PASS"
                    "CHECK: w16_code PASS"
                    "CHECK: space_destroyed PASS"
                    "CHECK: volumes_released PASS"
                    "TEST_RESULT: PASS"
                REJECT
                    "DLL_STUB:"
                    "APP: fault"
                    "USER_EXCEPTION:"
                    "PANIC:")

            # W1's Q101DOS from C:\W16, by DOS3Call and by a raw INT 21h, which
            # answer alike: drive, directory, transfer area, a search, a
            # temporary file, space, version, CON, a file read.
            forever95_add_qemu_test(
                NAME gui.w16_dos
                SUITE gui.w16_run
                ALSO_CPU 486
                APP "${FOREVER95_APP_W16_RUN_FIXTURE}"
                SYSTEM c_drive
                LIBRARIES "${FOREVER95_DISK_W16}"
                INPUT "${CMAKE_CURRENT_SOURCE_DIR}/w16/run/dos.txt"
                LABELS "component;win32;process;gui;win16"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16DOS.txt"
                EXPECT
                    "CHECK: volume_offered PASS"
                    "LOADED: C:\\WINDOWS\\SYSTEM\\W16HOST.EXE"
                    "LOADED: C:\\W16\\W16DOS.EXE"
                    "CHECK: w16_started PASS"
                    "CHECK: w16_ended PASS"
                    "CHECK: w16_code PASS"
                    "CHECK: space_destroyed PASS"
                    "CHECK: volumes_released PASS"
                    "TEST_RESULT: PASS"
                REJECT
                    "DLL_STUB:"
                    "APP: fault"
                    "USER_EXCEPTION:"
                    "PANIC:")

            # The kit itself: InitTask, WaitEvent and InitApp, a line through
            # DOS3Call's 40h, and 16 through its 4Ch.
            forever95_add_runtime_test(
                NAME run.w16_print
                ALSO_CPU 486
                APP "${w16_print_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16"
                EXPECT
                    "APP: entered"
                    "APP_STDOUT: W16PRINT:hello|n=1"
                    "RUN: exited"
                    "APP_EXIT: 16"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # ADR-275: an entry the host has not built ends the task, naming
            # itself, with the host's own 104h.
            forever95_add_runtime_test(
                NAME run.w16_stub
                APP "${w16_stub_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16"
                EXPECT
                    "APP: entered"
                    "APP_STDOUT: W16STUB:calling"
                    "DLL_STUB: USER!OPENCOMM"
                    "RUN: exited"
                    "APP_EXIT: 260"
                    "RUN: done"
                REJECT
                    "W16STUB:returned"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # ADR-277, W1's Q101IOPL, Q101VERS and Q101FLT3: the interrupt
            # flag, ports, HLT and INT 3 in 16-bit code, INT 2Fh's functions
            # and a raw INT 21h as Windows 95 answered them, and vectors of the
            # program's own, one chaining to the host's.
            forever95_add_runtime_test(
                NAME run.w16_iopl
                APP "${w16_iopl_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16IOPL.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 17"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # A divide error ends the task with its exception, as the DOS host
            # ends a DOS program (PROVISIONAL: G3c shows Windows 95's box).
            forever95_add_runtime_test(
                NAME run.w16_fault
                APP "${w16_fault_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16"
                ALLOW_FAULTS "raised code=C0000094"
                EXPECT
                    "APP: entered"
                    "APP_STDOUT: W16FAULT:dividing"
                    "USER_EXCEPTION: pid=1 tid=1 raised code=C0000094"
                    "PROCESS_EXIT: pid=1 reason=exception code=C0000094"
                    "RUN: faulted"
                    "RUN: done"
                REJECT
                    "W16FAULT:returned"
                    "APP_EXIT:"
                    "DLL_STUB:"
                    "PANIC:"
                    "CPU_EXCEPTION:")

            # W1's Q101TASK: the registers at the task's entry and InitTask's,
            # its instance data, PSP, tail and environment as Windows 95 laid
            # them out, and KERNEL's names for its module and task; the
            # environment and the path are the boot's.
            forever95_add_runtime_test(
                NAME run.w16_task
                APP "${w16_task_program}"
                ARGS "first second"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16TASK.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 19"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # W1's Q101VERS, line for line: GetVersion, GetWinFlags, the
            # constants KERNEL's loader writes, and DOS's versions by DOS3Call
            # and by a raw INT 21h.
            forever95_add_runtime_test(
                NAME run.w16_vers
                APP "${w16_vers_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16VERS.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 20"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # ADR-278, ADR-283, M1: Acrobat Reader 3.01's installer, its 16-bit
            # SETUP.EXE with _SETUP.DLL and its script from C:\\SETUP (local: the
            # files the survey carved from acrobat3.exe, pinned), watched: its
            # status dialog and progress bar (control 7301), the engine it
            # unpacks to C:\\WINDOWS\\TEMP, equal to the survey's copy, and,
            # since our kernel refuses the engine (VERSION.DLL and the rest are
            # G5's), its own box (120 bytes, their sum 10935), which the watcher
            # answers; then its end.
            set(acro_carve "${CMAKE_SOURCE_DIR}/local/w16/acro3/carve")
            set(acro_setup_sha256 "8b40dd7bb91ca280e90f9097697b0f93c4c1b732caeec9bb10e7d3a888a3d876")
            set(acro_setup_dll_sha256 "4a727815c5e1a2089782775e3c4e3ae54c5723c2a449326509ec839cfc2b7367")
            set(acro_engine "${CMAKE_SOURCE_DIR}/local/w16/acro3/inst32i/_INS0432._MP")
            set(acro_engine_sha256 "9ff22ae7fea54e0e7de343f2bff19be929dba14d6db6d25016d50796774167fe")
            if(EXISTS "${acro_carve}/setup.exe" AND EXISTS "${acro_carve}/_setup.dll" AND
               EXISTS "${acro_engine}")
                file(SHA256 "${acro_carve}/setup.exe" setup_sha256)
                file(SHA256 "${acro_carve}/_setup.dll" setup_dll_sha256)
                file(SHA256 "${acro_engine}" engine_sha256)
            endif()
            if(setup_sha256 STREQUAL acro_setup_sha256 AND
               setup_dll_sha256 STREQUAL acro_setup_dll_sha256 AND
               engine_sha256 STREQUAL acro_engine_sha256)
                set(setup_manifest "${CMAKE_CURRENT_BINARY_DIR}/disks/w16_setup.txt")
                set(setup_entries "dir WINDOWS\ndir WINDOWS\\SYSTEM\ndir WINDOWS\\TEMP\nfile WINDOWS\\SYSTEM\\W16HOST.EXE ${FOREVER95_W16HOST_PROGRAM}\nfile WINDOWS\\SYSTEM\\DOSHOST.EXE ${FOREVER95_DOSHOST_PROGRAM}\ndir EXPECT\nfile EXPECT\\ENGINE.BIN ${acro_engine}\ndir SETUP\n")
                set(setup_files "${FOREVER95_W16HOST_PROGRAM}" "${FOREVER95_DOSHOST_PROGRAM}"
                                "${acro_engine}")
                foreach(name setup.exe _setup.dll setup.ins setup.pkg _setup.lib _inst32i.ex_
                        _isdel.exe)
                    string(TOUPPER "${name}" upper)
                    string(APPEND setup_entries "file SETUP\\${upper} ${acro_carve}/${name}\n")
                    list(APPEND setup_files "${acro_carve}/${name}")
                endforeach()
                file(CONFIGURE OUTPUT "${setup_manifest}" CONTENT "${setup_entries}" @ONLY)
                forever95_build_disk(
                    NAME w16_setup
                    MANIFEST "${setup_manifest}"
                    FILES ${setup_files}
                    OUT_VARIABLE w16_setup_disk)
                forever95_add_qemu_test(
                    NAME gui.w16_setup
                    SUITE gui.w16_watch
                    APP "${FOREVER95_APP_W16_WATCH_FIXTURE}"
                    SYSTEM c_drive
                    LIBRARIES "${w16_setup_disk}"
                    INPUT "${CMAKE_CURRENT_SOURCE_DIR}/w16/run/setup.txt"
                    LABELS "component;win32;process;gui;win16;local"
                    EXPECT
                        "CHECK: volume_offered PASS"
                        "LOADED: C:\\SETUP\\SETUP.EXE"
                        "CHECK: w16_watch_started PASS"
                        "CHECK: w16_watch_dialog PASS"
                        "CHECK: w16_watch_progress PASS"
                        "CHECK: w16_watch_unpacked PASS"
                        "CHECK: w16_watch_box PASS"
                        "CHECK: w16_watch_answered PASS"
                        "CHECK: w16_watch_ended PASS"
                        "CHECK: space_destroyed PASS"
                        "CHECK: volumes_released PASS"
                        "TEST_RESULT: PASS"
                    REJECT
                        "DLL_STUB: KERNEL!"
                        "DLL_STUB: USER!"
                        "DLL_STUB: DOS!"
                        "DLL_STUB: GDI!"
                        "DLL_STUB: KEYBOARD!"
                        "APP: fault"
                        "USER_EXCEPTION:"
                        "PANIC:")
            endif()

            # ADR-283, M1: the installer's 16-bit deleter, _ISDEL.EXE (local,
            # pinned), run alone from C:\\SETUP with a list in C:\\WINDOWS naming
            # two files (local/w16/acro3/isdel: the list's layout and the
            # messages' names are the installer's, kept out of the tree):
            # watched through its hidden window, its answer to the query, the
            # files deleted at its 3 s timer, its list gone, its done
            # broadcast, sent once after them, and its end.
            set(isdel_inputs "${CMAKE_SOURCE_DIR}/local/w16/acro3/isdel")
            set(isdel_sha256 "b526045cdf964674851fe70b54c1b486a78647be1aecb66bccc61d0a56eba183")
            if(EXISTS "${acro_carve}/_isdel.exe" AND EXISTS "${isdel_inputs}/watch.txt" AND
               EXISTS "${isdel_inputs}/_delis43.ini")
                file(SHA256 "${acro_carve}/_isdel.exe" isdel_file_sha256)
            endif()
            if(isdel_file_sha256 STREQUAL isdel_sha256)
                set(isdel_files_dir "${CMAKE_CURRENT_BINARY_DIR}/disks/w16_isdel")
                file(MAKE_DIRECTORY "${isdel_files_dir}")
                file(WRITE "${isdel_files_dir}/A.TMP" "the first file to delete\r\n")
                file(WRITE "${isdel_files_dir}/B.TMP" "the second file to delete\r\n")
                set(isdel_manifest "${CMAKE_CURRENT_BINARY_DIR}/disks/w16_isdel.txt")
                file(CONFIGURE OUTPUT "${isdel_manifest}" CONTENT "dir WINDOWS
dir WINDOWS\\SYSTEM
file WINDOWS\\SYSTEM\\W16HOST.EXE ${FOREVER95_W16HOST_PROGRAM}
file WINDOWS\\_DELIS43.INI ${isdel_inputs}/_delis43.ini
dir SETUP
file SETUP\\_ISDEL.EXE ${acro_carve}/_isdel.exe
dir ISDEL
file ISDEL\\A.TMP ${isdel_files_dir}/A.TMP
file ISDEL\\B.TMP ${isdel_files_dir}/B.TMP
" @ONLY)
                forever95_build_disk(
                    NAME w16_isdel
                    MANIFEST "${isdel_manifest}"
                    FILES "${FOREVER95_W16HOST_PROGRAM}" "${isdel_inputs}/_delis43.ini"
                          "${acro_carve}/_isdel.exe" "${isdel_files_dir}/A.TMP"
                          "${isdel_files_dir}/B.TMP"
                    OUT_VARIABLE w16_isdel_disk)
                forever95_add_qemu_test(
                    NAME gui.w16_isdel
                    SUITE gui.w16_isdel
                    APP "${FOREVER95_APP_W16_ISDEL_FIXTURE}"
                    SYSTEM c_drive
                    LIBRARIES "${w16_isdel_disk}"
                    INPUT "${isdel_inputs}/watch.txt"
                    LABELS "component;win32;process;gui;win16;local"
                    EXPECT
                        "CHECK: volume_offered PASS"
                        "LOADED: C:\\SETUP\\_ISDEL.EXE"
                        "CHECK: w16_isdel_started PASS"
                        "CHECK: w16_isdel_window PASS"
                        "CHECK: w16_isdel_answered PASS"
                        "CHECK: w16_isdel_deleted PASS"
                        "CHECK: w16_isdel_list_gone PASS"
                        "CHECK: w16_isdel_done PASS"
                        "CHECK: w16_isdel_timed PASS"
                        "CHECK: w16_isdel_ended PASS"
                        "CHECK: space_destroyed PASS"
                        "CHECK: volumes_released PASS"
                        "TEST_RESULT: PASS"
                    REJECT
                        "DLL_STUB:"
                        "APP: fault"
                        "USER_EXCEPTION:"
                        "PANIC:")
            endif()

            # wsprintf and wvsprintf as a 16-bit program calls them.
            forever95_add_runtime_test(
                NAME run.w16_fmt
                APP "${w16_fmt_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16FMT.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 31"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # FatalAppExit: its box answered with Enter, then the task's end with
            # FFh (PROVISIONAL: B8 measures Windows 95's box and end).
            forever95_add_runtime_test(
                NAME run.w16_fatal
                APP "${w16_fatal_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/enter_box.script"
                INPUT_READY "RUN: waiting for input"
                LABELS "runtime;process;win32;win16;gui;input"
                EXPECT
                    "APP: entered"
                    "APP_STDOUT: W16FATAL:calling"
                    "RUN: waiting for input"
                    "RUN: exited"
                    "APP_EXIT: 255"
                    "RUN: done"
                REJECT
                    "W16FATAL:returned"
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # A 16-bit "Hello, world!" box, answered with Enter: OK's 1, then 16.
            forever95_add_runtime_test(
                NAME run.w16_hello
                APP "${w16_hello_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/enter_box.script"
                INPUT_READY "RUN: waiting for input"
                LABELS "runtime;process;win32;win16;gui;input"
                EXPECT
                    "APP: entered"
                    "RUN: waiting for input"
                    "APP_STDOUT: W16HELLO:box|answer=1"
                    "RUN: exited"
                    "APP_EXIT: 16"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # USER's and KEYBOARD's calls that need no window: text, code pages,
            # the screen's width, registered messages (W2: one table, case
            # ignored), the tick count, a message to HWND_BROADCAST (1, as W2
            # measured Windows 95 answer it).
            forever95_add_runtime_test(
                NAME run.w16_user
                APP "${w16_user_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16USER.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 30"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # W1's Q101MS16 on Windows 95: a 16-bit window made and shown, the
            # messages its procedure gets in order and what their structures
            # hold. Windows 95 sent this window three more: a second
            # WM_WINDOWPOSCHANGING (flags 0003) and a WM_QUERYDRAGICON after each
            # caption WM_GETTEXT; ours sends what it sends a 32-bit window
            # (Q01CREAT), queued with the 3.10 look and asked of B8. W1's
            # MINMAXINFO also had 160,24 in ptReserved, a minimized window's
            # size, where USER32 leaves 0 (B8 asks what a 32-bit window gets).
            forever95_add_runtime_test(
                NAME run.w16_window
                APP "${w16_window_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16;gui"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16WIN.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 16"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # A 16-bit window's place, state, text, family and focus through
            # USER's calls, and USER's rectangle arithmetic in RECT16s.
            forever95_add_runtime_test(
                NAME run.w16_geometry
                APP "${w16_geometry_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16;gui"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16GEO.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 16"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # A timer on a 16-bit window, and one on no window with a
            # MakeProcInstance'd TIMERPROC that GetMessage hands out in lParam
            # as the program gave it and DispatchMessage calls.
            forever95_add_runtime_test(
                NAME run.w16_timer
                APP "${w16_timer_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16;gui"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16TIMER.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 16"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # GDI's objects read back as 16-bit structures, whole and cut
            # short, and a memory DC's selections, colours, mode, saved states,
            # clip and sizes.
            forever95_add_runtime_test(
                NAME run.w16_gdi
                APP "${w16_gdi_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16;gui"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16GDI.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 16"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # A 16-bit window painted: WM_PAINT's PAINTSTRUCT, what FillRect,
            # FrameRect and DrawText leave on the screen, and the update
            # region InvalidateRect and ValidateRect leave.
            forever95_add_runtime_test(
                NAME run.w16_paint
                APP "${w16_paint_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16;gui"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16PAINT.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 16"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # A 16-bit program's own icon and cursor from its resources, drawn
            # and read back by pixel, each load answering one handle; the
            # system's own by number; FindResource's place, found 40 times.
            forever95_add_runtime_test(
                NAME run.w16_res
                APP "${w16_res_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16;gui"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16RES.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 16"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # W1's Q101DLG: a 16-bit dialog from its template, the messages it
            # and a custom control get as it is made, its controls, Tab, an
            # SS_ICON's icon from the program, the items' calls, DWL_DLGPROC,
            # an answer with junk in DX not taken as handled, a modal result.
            # Windows 95 gives a 3.10 program's dialog a bold font and 7x13
            # units, where W1 measured its places, and keeps WS_BORDER on its
            # custom control and list box (50810000, 50800001); ours are the
            # 4.0 look's, whose dialogs make every border a client edge.
            forever95_add_runtime_test(
                NAME run.w16_dialog
                APP "${w16_dlg_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16;gui"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16DLG.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 16"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # The calls the corpus of 16-bit programs makes most, past those of
            # a window's life, each with an answer or a pixel to hold.
            forever95_add_runtime_test(
                NAME run.w16_more
                APP "${w16_more_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16;gui"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16MORE.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 16"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # W2's Q102BC16 within one task: HWND_BROADCAST from 16-bit code, sent
            # to every top-level window but no child, in z-order, and posted to
            # every one but the owned; its name matched without case.
            forever95_add_runtime_test(
                NAME run.w16_broadcast
                APP "${w16_bcast_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16;gui"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16BCAST.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 16"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # W1's message pair across widths and processes (Q101MS16, Q101MS32),
            # from C:\W16: W16MSG WinExecs MSG32.EXE and the two send each other
            # what Win16 packs or points with; each window's procedure prints what
            # it got, handles as relations, in two interleaved streams; and each
            # adds an item to the other process's list box, as W1 measured
            # (ADR-287).
            forever95_add_qemu_test(
                NAME gui.w16_msg
                SUITE gui.w16_run
                APP "${FOREVER95_APP_W16_RUN_FIXTURE}"
                SYSTEM c_drive
                LIBRARIES "${FOREVER95_DISK_W16}"
                INPUT "${CMAKE_CURRENT_SOURCE_DIR}/w16/run/msg.txt"
                LABELS "component;win32;process;gui;win16"
                EXPECT
                    "CHECK: volume_offered PASS"
                    "LOADED: C:\\W16\\MSG32.EXE"
                    "APP_STDOUT: W16MSG:started|winexec_ok=1"
                    "APP_STDOUT: W16MSG:ready|hwnd32=1"
                    "APP_STDOUT: W16MSG:sent|what=WM_COMMAND|answer=00000000"
                    "APP_STDOUT: W16MSG:sent|what=WM_CTLCOLOR|answer=00000000"
                    "APP_STDOUT: W16MSG:sent|what=WM_HSCROLL|answer=00000000"
                    "APP_STDOUT: W16MSG:sent|what=WM_MENUSELECT|answer=00000000"
                    "APP_STDOUT: W16MSG:sent|what=WM_ACTIVATE|answer=00000000"
                    "APP_STDOUT: W16MSG:sent|what=WM_SETTEXT|answer=00000001"
                    "APP_STDOUT: W16MSG:sent|what=WM_GETTEXT|answer=00000006"
                    "APP_STDOUT: W16MSG:gettext|text=TEXT32"
                    "APP_STDOUT: W16MSG:sent|what=WM_USER+1|answer=7777BBBB"
                    "APP_STDOUT: W16MSG:other_wndproc|thunk=1"
                    "APP_STDOUT: W16MSG:sent|what=LB_ADDSTRING|answer=00000000"
                    "APP_STDOUT: W16MSG:list16|count=1|item=item32"
                    "APP_STDOUT: W16MSG:got|msg=0111|wp=1234|lp_low_is_hwnd32=1|lp_high=0005"
                    "APP_STDOUT: W16MSG:got|msg=0019|wp_set=1|lp_low_is_hwnd32=1|lp_high=0003"
                    "APP_STDOUT: W16MSG:got|msg=0114|wp=0004|lp_low=004D|lp_high_is_hwnd32=1"
                    "APP_STDOUT: W16MSG:got|msg=011F|wp=0042|lp=00000010"
                    "APP_STDOUT: W16MSG:got|msg=0006|wp=0001|lp_low_is_hwnd32=1|lp_high=0000"
                    "APP_STDOUT: W16MSG:got|msg=000C|text=From32"
                    "APP_STDOUT: W16MSG:got|msg=000D|wp=0040"
                    "APP_STDOUT: W16MSG:got|msg=0401|wp=ABCD|lp=12345678"
                    "APP_STDOUT: W16MSG:done|done=1"
                    "APP_STDOUT: W16MSG32:start|found_hwnd16=1|window=1"
                    "APP_STDOUT: W16MSG32:got|msg=00000111|wp=00051234|lp_is_hwnd16=1"
                    "APP_STDOUT: W16MSG32:got|msg=00000135|wp_set=1|lp_is_hwnd16=1"
                    "APP_STDOUT: W16MSG32:got|msg=00000114|wp=004D0004|lp_is_hwnd16=1"
                    "APP_STDOUT: W16MSG32:got|msg=0000011F|wp=00100042|lp=00000000"
                    "APP_STDOUT: W16MSG32:got|msg=00000006|wp=00000001|lp_is_hwnd16=1"
                    "APP_STDOUT: W16MSG32:got|msg=0000000C|text=From16"
                    "APP_STDOUT: W16MSG32:got|msg=0000000D|wp=00000040"
                    "APP_STDOUT: W16MSG32:got|msg=00000401|wp=0000ABCD|lp=12345678"
                    "APP_STDOUT: W16MSG32:sent|WM_COMMAND=00000000|WM_CTLCOLORBTN=00000000|WM_HSCROLL=00000000|WM_MENUSELECT=00000000|WM_ACTIVATE=00000000"
                    "APP_STDOUT: W16MSG32:sent_text|WM_SETTEXT=00000001|WM_GETTEXT=00000006|text=TEXT16|WM_USER+1=5555AAAA|other_wndproc_thunk=1"
                    "APP_STDOUT: W16MSG32:list|LB_ADDSTRING=00000000|count=00000001|item=item16"
                    "CHECK: w16_started PASS"
                    "CHECK: w16_ended PASS"
                    "CHECK: w16_code PASS"
                    "CHECK: space_destroyed PASS"
                    "CHECK: volumes_released PASS"
                    "TEST_RESULT: PASS"
                REJECT
                    "DLL_STUB:"
                    "APP: fault"
                    "USER_EXCEPTION:"
                    "PANIC:")

            # hand.shell's 16-bit demo driving itself: its class's icon and
            # menu, its painting, three ticks of its clock, its About box with
            # its own icon, opened and closed.
            forever95_add_runtime_test(
                NAME run.w16_demo
                APP "${w16_demot_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16;gui"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16DEMOT.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 16"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # A program's own resources, bound from a resource script: strings
            # from its string table, and a block of bytes found twice to one
            # handle, loaded, locked and sized.
            forever95_add_runtime_test(
                NAME run.w16_strs
                APP "${w16_strs_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16STRS.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 16"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # KERNEL's selector calls: copies, code and data aliases (W2: F3h with
            # the code's limit), bases, limits, PrestoChangoSelector, FreeSelector.
            forever95_add_runtime_test(
                NAME run.w16_sel
                APP "${w16_sel_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16SEL.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 29"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # Catch and Throw: Catch answers 0, then the value Throw sends back
            # from five calls deeper.
            forever95_add_runtime_test(
                NAME run.w16_catch
                APP "${w16_catch_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16CATCH.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 28"
                    "RUN: done"
                REJECT
                    "W16CATCH:not_reached"
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # KERNEL's strings and copies: lstrcpy, lstrcat, lstrcpyn, hmemcpy
            # across a block's tiles, IsDBCSLeadByte, SetErrorMode, a debug
            # string and Yield.
            forever95_add_runtime_test(
                NAME run.w16_str
                APP "${w16_str_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16STR.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 25"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # W1's Q101GMEM through KERNEL's calls: sizes, flags, limits and
            # handles as Windows 95 gave them, tiles past 64 KiB, blocks that
            # grow in place or move, LockSegment of the program's own data.
            forever95_add_runtime_test(
                NAME run.w16_gmem
                APP "${w16_gmem_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16GMEM.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 21"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")

            # W1's Q101LMEM through KERNEL's calls: the program's own heap, its
            # blocks' places from the heap's start, and a heap LocalInit makes
            # in a block of its own, byte for byte as Windows 95 left it but
            # for the addresses in it.
            forever95_add_runtime_test(
                NAME run.w16_lmem
                APP "${w16_lmem_program}"
                LIBRARIES "${FOREVER95_W16HOST_PROGRAM}"
                LABELS "runtime;process;win32;win16"
                STDOUT_EXACT "${CMAKE_CURRENT_SOURCE_DIR}/w16/expect/W16LMEM.txt"
                EXPECT
                    "APP: entered"
                    "RUN: exited"
                    "APP_EXIT: 22"
                    "RUN: done"
                REJECT
                    "DLL_STUB:"
                    "PE_ERROR:"
                    "PANIC:"
                    "CPU_EXCEPTION:"
                    "USER_EXCEPTION:")
        endif()
    endif()

    # ADR-273: C: with the real DOS host in C:\WINDOWS\SYSTEM, and the hello
    # programs and SPIN.EXE, which never ends, in C:\DOS; no host is among the
    # modules, so the drive's runs.
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/disks/dos_hello.txt"
        CONTENT "dir DOS\nfile DOS\\HELLO.COM ${FOREVER95_DOS_DIR}/HELLO.COM\nfile DOS\\HELLO.EXE ${FOREVER95_DOS_DIR}/HELLO.EXE\nfile DOS\\SPIN.EXE ${FOREVER95_DOS_DIR}/SPIN.EXE\nfile DOS\\NOOUT.COM ${FOREVER95_DOS_DIR}/NOOUT.COM\nfile DOS\\EX80.COM ${FOREVER95_DOS_DIR}/EX80.COM\nfile DOS\\EXFF.COM ${FOREVER95_DOS_DIR}/EXFF.COM\nfile DOS\\HELLOC.EXE ${FOREVER95_DOS_DIR}/HELLO.COM\nfile DOS\\HELLOM.COM ${FOREVER95_DOS_DIR}/HELLO.EXE\ndir WINDOWS\ndir WINDOWS\\SYSTEM\nfile WINDOWS\\SYSTEM\\DOSHOST.EXE ${FOREVER95_DOSHOST_PROGRAM}\n"
        @ONLY)
    forever95_build_disk(
        NAME dos_hello
        MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/disks/dos_hello.txt"
        FILES "${FOREVER95_DOS_DIR}/HELLO.COM" "${FOREVER95_DOS_DIR}/HELLO.EXE"
              "${FOREVER95_DOS_DIR}/SPIN.EXE" "${FOREVER95_DOS_DIR}/NOOUT.COM"
              "${FOREVER95_DOS_DIR}/EX80.COM" "${FOREVER95_DOS_DIR}/EXFF.COM"
              "${FOREVER95_DOSHOST_PROGRAM}"
        OUT_VARIABLE FOREVER95_DISK_DOS_HELLO)

    # ADR-273, W1 §8: DOS programs started by a console program run in its
    # console, leave its title, and end with their codes.
    forever95_build_pe_fixture(
        NAME app_dos_parent
        SOURCE app_dos_parent.c
        DEF kernel32_dos_parent.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_DOS_PARENT_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.dos_console_parent
        ALSO_CPU 486
        APP "${FOREVER95_APP_DOS_PARENT_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_DOS_HELLO}"
        LABELS "component;win32;process"
        EXPECT
            "CHECK: volume_offered PASS"
            "APP: entered"
            "LOADED: C:\\WINDOWS\\SYSTEM\\DOSHOST.EXE"
            "LOADED: C:\\DOS\\HELLO.COM"
            "LOADED: C:\\DOS\\HELLO.EXE"
            "APP_STDOUT: Hello, world!"
            "CHECK: dos_parent_com PASS"
            "CHECK: dos_parent_mz PASS"
            "CHECK: dos_parent_high_codes PASS"
            "CHECK: dos_parent_mz_named_com PASS"
            "CHECK: dos_parent_com_named_exe PASS"
            "CHECK: dos_parent_title PASS"
            "CHECK: dos_parent_stack_balance PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "DLL_STUB:"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # ADR-306, D1CON and Q101DCOC on Windows 95: a DOS program's screen in a
    # console program's console. D1SCR.EXE writes rows 0, 23 and 24 in video
    # memory, sets a block cursor and prints a line at row 10, and HELLO.COM
    # prints at the cursor it left; the parent reads its console back.
    if(FOREVER95_CAN_BUILD_NE_FIXTURES)
        file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/disks/dos_screen.txt"
            CONTENT "dir DOS\nfile DOS\\D1SCR.EXE ${dos_d1scr_program}\nfile DOS\\HELLO.COM ${FOREVER95_DOS_DIR}/HELLO.COM\ndir WINDOWS\ndir WINDOWS\\SYSTEM\nfile WINDOWS\\SYSTEM\\DOSHOST.EXE ${FOREVER95_DOSHOST_PROGRAM}\n"
            @ONLY)
        forever95_build_disk(
            NAME dos_screen
            MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/disks/dos_screen.txt"
            FILES "${dos_d1scr_program}" "${FOREVER95_DOS_DIR}/HELLO.COM"
                  "${FOREVER95_DOSHOST_PROGRAM}"
            OUT_VARIABLE FOREVER95_DISK_DOS_SCREEN)
        forever95_build_pe_fixture(
            NAME app_dos_screen
            SOURCE app_dos_screen.c
            DEF kernel32_dos_screen.def
            PROFILE minimal
            OUT_VARIABLE FOREVER95_APP_DOS_SCREEN_FIXTURE)
        forever95_add_qemu_test(
            NAME k32.dos_screen_parent
            ALSO_CPU 486
            APP "${FOREVER95_APP_DOS_SCREEN_FIXTURE}"
            SYSTEM c_drive
            LIBRARIES "${FOREVER95_DISK_DOS_SCREEN}"
            LABELS "component;win32;process"
            EXPECT
                "CHECK: volume_offered PASS"
                "APP: entered"
                "LOADED: C:\\DOS\\D1SCR.EXE"
                "CHECK: dos_screen_ran PASS"
                "CHECK: dos_screen_merged PASS"
                "CHECK: dos_screen_attributes PASS"
                "CHECK: dos_screen_line PASS"
                "CHECK: dos_screen_cursor PASS"
                "CHECK: dos_screen_shape PASS"
                "CHECK: dos_screen_size PASS"
                "LOADED: C:\\DOS\\HELLO.COM"
                "APP_STDOUT: Hello, world!"
                "CHECK: dos_screen_at_cursor PASS"
                "CHECK: space_destroyed PASS"
                "CHECK: volumes_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "DLL_STUB:"
                "APP: fault"
                "USER_EXCEPTION:"
                "PANIC:")
    endif()

    # ADR-277: DOS's files from V86, FILES.COM's bits, on C: with the DOS host
    # in C:\WINDOWS\SYSTEM, in every tree.
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/disks/dos_files.txt"
        CONTENT "dir DOS\nfile DOS\\FILES.COM ${FOREVER95_DOS_DIR}/FILES.COM\ndir WINDOWS\ndir WINDOWS\\SYSTEM\nfile WINDOWS\\SYSTEM\\DOSHOST.EXE ${FOREVER95_DOSHOST_PROGRAM}\n"
        @ONLY)
    forever95_build_disk(
        NAME dos_files
        MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/disks/dos_files.txt"
        FILES "${FOREVER95_DOS_DIR}/FILES.COM" "${FOREVER95_DOSHOST_PROGRAM}"
        OUT_VARIABLE FOREVER95_DISK_DOS_FILES)
    forever95_build_pe_fixture(
        NAME app_dos_files
        SOURCE app_dos_files.c
        DEF kernel32_dos_files.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_DOS_FILES_FIXTURE)
    forever95_add_qemu_test(
        NAME k32.dos_files
        ALSO_CPU 486
        APP "${FOREVER95_APP_DOS_FILES_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_DOS_FILES}"
        LABELS "component;win32;process"
        EXPECT
            "CHECK: volume_offered PASS"
            "APP: entered"
            "LOADED: C:\\DOS\\FILES.COM"
            "CHECK: dos_files_create PASS"
            "CHECK: dos_files_read_back PASS"
            "CHECK: dos_files_duplicate PASS"
            "CHECK: dos_files_read_only PASS"
            "CHECK: dos_files_size_date PASS"
            "CHECK: dos_files_attributes PASS"
            "CHECK: dos_files_rename PASS"
            "CHECK: dos_files_delete PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "DLL_STUB:"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # ADR-277: DOS's directories, searches, temporary files and clock from
    # V86, DIRS.COM's bits, on the same disk.
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/disks/dos_dirs.txt"
        CONTENT "dir DOS\nfile DOS\\DIRS.COM ${FOREVER95_DOS_DIR}/DIRS.COM\ndir WINDOWS\ndir WINDOWS\\SYSTEM\nfile WINDOWS\\SYSTEM\\DOSHOST.EXE ${FOREVER95_DOSHOST_PROGRAM}\n"
        @ONLY)
    forever95_build_disk(
        NAME dos_dirs
        MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/disks/dos_dirs.txt"
        FILES "${FOREVER95_DOS_DIR}/DIRS.COM" "${FOREVER95_DOSHOST_PROGRAM}"
        OUT_VARIABLE FOREVER95_DISK_DOS_DIRS)
    forever95_build_pe_fixture(
        NAME app_dos_dirs
        SOURCE app_dos_files.c
        DEF kernel32_dos_files.def
        PROFILE minimal
        DEFINES DIRS_CASE=1
        OUT_VARIABLE FOREVER95_APP_DOS_DIRS_FIXTURE)
    forever95_add_qemu_test(
        NAME k32.dos_dirs
        ALSO_CPU 486
        APP "${FOREVER95_APP_DOS_DIRS_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_DOS_DIRS}"
        LABELS "component;win32;process"
        EXPECT
            "CHECK: volume_offered PASS"
            "APP: entered"
            "LOADED: C:\\DOS\\DIRS.COM"
            "CHECK: dos_dirs_directory PASS"
            "CHECK: dos_dirs_relative PASS"
            "CHECK: dos_dirs_search PASS"
            "CHECK: dos_dirs_dta PASS"
            "CHECK: dos_dirs_temporary PASS"
            "CHECK: dos_dirs_drive PASS"
            "CHECK: dos_dirs_clock PASS"
            "CHECK: dos_dirs_remove PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "DLL_STUB:"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    if(FOREVER95_GUI)
        # ADR-273, W1 §8: a DOS program started from a program with no console
        # gets a window of its own, which stays "Finished - HELLO" once HELLO has
        # ended, its process alive, until the window is closed; DETACHED_PROCESS,
        # SW_HIDE and the Run box's ShellExecuteA too.
        forever95_build_pe_fixture(
            NAME app_dos_finished
            SOURCE app_dos_finished.c
            DEF kernel32_dos_finished.def
            LIBRARIES user32_dos_finished.def shell32_dos_finished.def
            PROFILE minimal
            OUT_VARIABLE dos_finished_fixture)

        forever95_add_qemu_test(
            NAME gui.dos_finished
            APP "${dos_finished_fixture}"
            SYSTEM c_drive
            LIBRARIES "${FOREVER95_DISK_DOS_HELLO}"
            CONSOLE_VIEW
            LABELS "component;win32;gui;process"
            TIMEOUT 120
            EXPECT
                "CHECK: volume_offered PASS"
                "LOADED: C:\\WINDOWS\\SYSTEM\\DOSHOST.EXE"
                "APP_STDOUT: Hello, world!"
                "CHECK: dos_finished_plain PASS"
                "CHECK: dos_finished_new_console PASS"
                "CHECK: dos_finished_detached PASS"
                "CHECK: dos_finished_hidden PASS"
                "CHECK: dos_finished_shell PASS"
            "CHECK: dos_finished_mz PASS"
                "CHECK: dos_finished_unseen PASS"
                "CHECK: dos_finished_stack_balance PASS"
                "CHECK: view_ended PASS"
                "CHECK: volumes_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "DLL_STUB:"
                "APP: fault"
                "USER_EXCEPTION:"
                "PANIC:")

        # ADR-273, W2 §5: given standard handles that are not a console, an MZ
        # program writes into them and ends at once; a .COM writes to its own
        # window, which stays "Finished" until it is closed.
        forever95_build_pe_fixture(
            NAME app_dos_redirect
            SOURCE app_dos_redirect.c
            DEF kernel32_dos_redirect.def
            LIBRARIES user32_dos_redirect.def
            PROFILE minimal
            OUT_VARIABLE dos_redirect_fixture)

        forever95_add_qemu_test(
            NAME gui.dos_redirect
            APP "${dos_redirect_fixture}"
            SYSTEM c_drive
            LIBRARIES "${FOREVER95_DISK_DOS_HELLO}"
            CONSOLE_VIEW
            LABELS "component;win32;gui;process"
            TIMEOUT 60
            EXPECT
                "CHECK: volume_offered PASS"
                "CHECK: dos_redirect_mz PASS"
                "CHECK: dos_redirect_com PASS"
            "CHECK: dos_redirect_char PASS"
            "CHECK: dos_redirect_path PASS"
                "CHECK: dos_redirect_stack_balance PASS"
                "CHECK: view_ended PASS"
                "CHECK: volumes_released PASS"
                "TEST_RESULT: PASS"
            REJECT
                "APP_STDOUT:"
                "DLL_STUB:"
                "APP: fault"
                "USER_EXCEPTION:"
                "PANIC:")
    endif()

    # ADR-269: with no DOS host, the same boot is no program, as before.
    forever95_add_runtime_test(
        NAME run.foreign_no_host
        APP "${FOREVER95_FOREIGN_DIR}/HELLO.COM"
        LABELS "runtime;process;win32"
        EXPECT
            "PE_ERROR: BAD_MZ"
            "RUN: done"
        REJECT
            "APP: entered"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-269: with DOSHOST.EXE in C:\WINDOWS\SYSTEM as well as among the
    # boot's modules, the drive's is the one that starts (ADR-200), held as
    # any program read from a drive is.
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/disks/foreign_system.txt"
        CONTENT "${foreign_manifest}dir WINDOWS\ndir WINDOWS\\SYSTEM\nfile WINDOWS\\SYSTEM\\DOSHOST.EXE ${FOREVER95_DOSHOST_FIXTURE}\n"
        @ONLY)
    forever95_build_disk(
        NAME foreign_system
        MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/disks/foreign_system.txt"
        FILES ${foreign_outputs} "${FOREVER95_DOSHOST_FIXTURE}"
        OUT_VARIABLE FOREVER95_DISK_FOREIGN_SYSTEM)

    forever95_add_qemu_test(
        NAME k32.foreign_system_host
        SUITE k32.foreign_drive
        APP "${FOREVER95_APP_FOREIGN_DRIVE_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_FOREIGN_SYSTEM}" "${FOREVER95_DOSHOST_FIXTURE}"
        LABELS "component;win32;process"
        EXPECT
            "CHECK: volume_offered PASS"
            "APP: entered"
            "LOADED: C:\\WINDOWS\\SYSTEM\\DOSHOST.EXE"
            "LOADED: C:\\FOREIGN\\HELLO.COM"
            "CHECK: com PASS"
            "CHECK: mz PASS"
            "CHECK: le PASS"
            "CHECK: seen PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # ADR-271: a process's own low megabyte, zeroed and writable up to 1 MiB,
    # where the kernel's pages begin and a read faults; the same megabyte when
    # asked for again; none for a child. Before it is given, and in the child,
    # a read of 0x500 faults as a null pointer's does.
    forever95_build_pe_fixture(
        NAME app_vm86_low
        SOURCE app_vm86_low.c
        DEF kernel32_vm86_low.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_VM86_LOW_FIXTURE)

    forever95_add_qemu_test(
        NAME vm86.low_memory
        ALSO_CPU 486
        APP "${FOREVER95_APP_VM86_LOW_FIXTURE}"
        LABELS "win32;mm"
        ALLOW_FAULTS "cr2=00000500" "cr2=00100000" "cr2=00000500"
        EXPECT
            "APP: entered"
            "CHECK: given PASS"
            "CHECK: zeroed PASS"
            "CHECK: writable PASS"
            "CHECK: bounded PASS"
            "CHECK: again PASS"
            "CHECK: child PASS"
            "CHECK: space_destroyed PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-270: real-mode code in virtual-8086 mode until it needs its host:
    # INT 21h and INT 30h past the instruction, OUT 80h and IN from 3F8h at
    # it with their ports, HLT, the host's registers in and back, a page
    # fault at FFFF:0010, and a spin a thread of the host's ends, preempted
    # like any program with no tick counted for the kernel.
    forever95_build_pe_fixture(
        NAME app_vm86_run
        SOURCE app_vm86_run.c
        DEF kernel32_vm86_run.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_VM86_RUN_FIXTURE)

    forever95_add_qemu_test(
        NAME vm86.run
        ALSO_CPU 486
        APP "${FOREVER95_APP_VM86_RUN_FIXTURE}"
        LABELS "win32;thread"
        EXPECT
            "APP: entered"
            "CHECK: not_run PASS"
            "CHECK: registers PASS"
            "CHECK: interrupt PASS"
            "CHECK: port PASS"
            "CHECK: halt PASS"
            "CHECK: fault PASS"
            "CHECK: preempted PASS"
            "CHECK: breakpoint PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: timer_kernel_ticks PASS"
            "TEST_RESULT: PASS"
        REJECT
            "USER_EXCEPTION:"
            "APP: fault"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-270: the guest's interrupt flag, kept virtual by the monitor: CLI,
    # STI, PUSHF, POPF, PUSHFD and IRET emulated with what the guest pushed and
    # popped, IOPL shown as 3 (PROVISIONAL), the flag given in the block and
    # taken from it, and a spin after CLI still preempted.
    forever95_build_pe_fixture(
        NAME app_vm86_flags
        SOURCE app_vm86_flags.c
        DEF kernel32_vm86_flags.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_VM86_FLAGS_FIXTURE)

    forever95_add_qemu_test(
        NAME vm86.flags
        ALSO_CPU 486
        APP "${FOREVER95_APP_VM86_FLAGS_FIXTURE}"
        LABELS "win32;thread"
        EXPECT
            "APP: entered"
            "CHECK: pushf PASS"
            "CHECK: popf PASS"
            "CHECK: pushfd PASS"
            "CHECK: iret PASS"
            "CHECK: kept PASS"
            "CHECK: cli_spin PASS"
            "CHECK: given PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: timer_kernel_ticks PASS"
            "TEST_RESULT: PASS"
        REJECT
            "USER_EXCEPTION:"
            "APP: fault"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-303: a run with a deadline, which the DOS host's timer needs, and
    # the interrupt window that ends a run when the guest turns its
    # interrupts on: one instruction after an STI, at once after a POPF or an
    # IRET, never between STI and a CLI after it; NT kept as the guest set it.
    forever95_build_pe_fixture(
        NAME app_vm86_stopped
        SOURCE app_vm86_stopped.c
        DEF kernel32_vm86_stopped.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_VM86_STOPPED_FIXTURE)

    forever95_add_qemu_test(
        NAME vm86.stopped
        ALSO_CPU 486
        APP "${FOREVER95_APP_VM86_STOPPED_FIXTURE}"
        LABELS "win32;thread"
        EXPECT
            "APP: entered"
            "CHECK: deadline PASS"
            "CHECK: past PASS"
            "CHECK: sti PASS"
            "CHECK: popf PASS"
            "CHECK: iret PASS"
            "CHECK: sti_cli PASS"
            "CHECK: on PASS"
            "CHECK: hidden PASS"
            "CHECK: nested PASS"
            "CHECK: untimed PASS"
            "CHECK: space_destroyed PASS"
            "CHECK: timer_kernel_ticks PASS"
            "TEST_RESULT: PASS"
        REJECT
            "USER_EXCEPTION:"
            "APP: fault"
            "PANIC:"
            "CPU_EXCEPTION:")

    # ADR-269: no DOSHOST.EXE anywhere, so a DOS program answers 193 as before.
    forever95_add_qemu_test(
        NAME k32.foreign_no_host
        APP "${FOREVER95_APP_FOREIGN_NO_HOST_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_FOREIGN}"
        LABELS "component;win32;process"
        EXPECT
            "CHECK: volume_offered PASS"
            "APP: entered"
            "CHECK: no_host PASS"
            "CHECK: space_destroyed PASS"
            "TEST_RESULT: PASS"
        REJECT
            "LOADED:"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # Mappings of files on C: (ADR-201), as Q70FIO's map phase and Q74MAP
    # measured them, over fs.mount's list and disk: a page takes the file's
    # bytes until it is first used, a view's writes reach the file at its
    # flush, its unmap and its process's end, the mapping holds its file, and
    # once the program and its child have ended every mapping and file is
    # given back.
    forever95_build_pe_fixture(
        NAME app_mapping_file
        SOURCE app_mapping_file.c
        DEF kernel32_mapping_file.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_MAPPING_FILE_FIXTURE)

    forever95_add_qemu_test(
        NAME k32.mapping_file
        ALSO_CPU 486
        APP "${FOREVER95_APP_MAPPING_FILE_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_MOUNT}"
        LABELS "component;win32;mm"
        EXPECT
            "COMPONENT: fat ready"
            "CHECK: volume_offered PASS"
            "CHECK: mapfile_fill PASS"
            "CHECK: mapfile_sizes PASS"
            "CHECK: mapfile_write_back PASS"
            "CHECK: mapfile_held PASS"
            "CHECK: mapfile_views PASS"
            "CHECK: mapfile_exit PASS"
            "CHECK: mapfile_copy PASS"
            "CHECK: mapfile_read_into PASS"
            "CHECK: mapfile_two_maps PASS"
            "CHECK: mapfile_stack_balance PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "CHECK: mappings_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # C: offered and never mounted (ADR-183): the kernel leaves the mount to
    # someone else, as it does for init, and nobody mounts it; the drive is
    # there, and everything that would read or change it is not ready.
    forever95_build_pe_fixture(
        NAME app_fs_unmounted
        SOURCE app_fs_unmounted.c
        DEF kernel32_fs_unmounted.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_FS_UNMOUNTED_FIXTURE)

    forever95_add_qemu_test(
        NAME fs.unmounted
        APP "${FOREVER95_APP_FS_UNMOUNTED_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_MOUNT}"
        LABELS "component;win32"
        EXPECT
            "COMPONENT: fat ready"
            "CHECK: volume_offered PASS"
            "CHECK: fs_unmounted_names PASS"
            "CHECK: fs_unmounted_files PASS"
            "CHECK: fs_unmounted_volume PASS"
            "CHECK: fs_unmounted_stack_balance PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "VOLUME: mounting"
            "C: mounted"
            "cannot be mounted"
            "refused"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # C: unmounted and mounted again by init's calls (ADR-183), the program
    # named init by its suite: what it wrote before is on the disk after, and
    # the handle and search it kept across the unmount answer not ready
    # without asking the server, which would not know them, and still close.
    forever95_build_pe_fixture(
        NAME app_fs_remount
        SOURCE app_fs_remount.c
        DEF kernel32_fs_remount.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_FS_REMOUNT_FIXTURE)

    forever95_add_qemu_test(
        NAME fs.remount
        APP "${FOREVER95_APP_FS_REMOUNT_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_MOUNT}"
        LABELS "component;win32"
        EXPECT
            "COMPONENT_OUT: fat: C: mounted, 8 sectors a cluster"
            "COMPONENT_OUT: fat: C: unmounted"
            "CHECK: volume_offered PASS"
            "CHECK: fs_remount_before PASS"
            "CHECK: fs_remount_unmounted PASS"
            "CHECK: fs_remount_mounted PASS"
            "CHECK: fs_remount_stale PASS"
            "CHECK: fs_remount_stack_balance PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "cannot be mounted"
            "refused"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # INI files on C: (ADR-191), by a program named init: Q71INI's cache, a
    # file another read writes back, files and directories that are not
    # there, a file deleted behind a write, SYSTEM.INI (from a module of the
    # boot) and WIN.INI standing in for the files C: lacks and made once
    # C:\WINDOWS is there, an unmount writing back first, a file on C: while
    # it is not mounted read and written as on a drive with no medium, a file
    # past the 65,501 bytes the calls read, and a change written back half a
    # second later with no call between.
    forever95_build_pe_fixture(
        NAME app_fs_profile
        SOURCE app_fs_profile.c
        DEF kernel32_fs_profile.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_FS_PROFILE_FIXTURE)

    forever95_add_qemu_test(
        NAME fs.profile
        APP "${FOREVER95_APP_FS_PROFILE_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_MOUNT}" "${CMAKE_SOURCE_DIR}/tests/init/profile/SYSTEM.INI"
        LABELS "component;win32"
        EXPECT
            "COMPONENT_OUT: fat: C: unmounted"
            "CHECK: volume_offered PASS"
            "CHECK: fs_profile_cache PASS"
            "CHECK: fs_profile_evict PASS"
            "CHECK: fs_profile_missing PASS"
            "CHECK: fs_profile_deleted PASS"
            "CHECK: fs_profile_stand_in PASS"
            "CHECK: fs_profile_unmount PASS"
            "CHECK: fs_profile_stack_balance PASS"
            "CHECK: fs_profile_cut PASS"
            "CHECK: fs_profile_by_time PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "PROFILE:"
            "refused"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # ADR-286: a section written into a file of blank lines only goes first,
    # the blank lines kept after it, as Windows 95 wrote Acrobat's
    # ACROREAD.INI (W1); any other file still gets it after a blank line.
    forever95_build_pe_fixture(
        NAME app_profile_blank
        SOURCE app_profile_blank.c
        DEF kernel32_profile_blank.def
        PROFILE minimal
        OUT_VARIABLE profile_blank_fixture)

    forever95_add_qemu_test(
        NAME k32.profile_blank
        APP "${profile_blank_fixture}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_MOUNT}"
        LABELS "component;win32"
        EXPECT
            "CHECK: volume_offered PASS"
            "CHECK: profile_blank_first PASS"
            "CHECK: profile_blank_read PASS"
            "CHECK: profile_blank_other PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # A profile call's thread ended while the toy server holds its read: the
    # calls' lock goes with it, and the server is told the close (ADR-191).
    forever95_build_pe_fixture(
        NAME app_profile_killed
        SOURCE app_profile_killed.c
        DEF kernel32_profile_killed.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_PROFILE_KILLED_FIXTURE)

    forever95_add_qemu_test(
        NAME fs.profile_killed
        APP "${FOREVER95_APP_PROFILE_KILLED_FIXTURE}"
        SYSTEM toyfs
        LABELS "component;win32"
        EXPECT
            "COMPONENT_OUT: toyfs: holding a read"
            "COMPONENT_OUT: toyfs: closed 7"
            "CHECK: volume_offered PASS"
            "CHECK: profile_killed_held PASS"
            "CHECK: profile_killed_after PASS"
            "CHECK: profile_killed_stack_balance PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "out of order"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # D: (ADR-195): the FAT12 disk Q72FLOP measured, in the primary slave, served
    # by the ATA component to a FAT server of its own beside C: on the RAM disk:
    # the drives, its type, volume and free space, files and a directory on it,
    # copies and moves across the two drives, the current directory there, the longest name and one past it, a write the
    # disk cannot hold, a root with no room left, and names relative to each
    # drive in a child started in D:\SUB by a parent in C:\W95T, which the mount
    # disk holds.
    forever95_build_pe_fixture(
        NAME app_fs_d
        SOURCE app_fs_d.c
        DEF kernel32_fs_d.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_FS_D_FIXTURE)

    forever95_add_qemu_test(
        NAME fs.d
        APP "${FOREVER95_APP_FS_D_FIXTURE}"
        SYSTEM c_drive_d_ide
        LIBRARIES "${FOREVER95_DISK_MOUNT}"
        SLAVE_DRIVE flop
        LABELS "component;win32"
        EXPECT
            "COMPONENT: fat ready"
            "COMPONENT: fat_d ready"
            "COMPONENT_OUT: ata: the second IDE disk: 8064 sectors"
            "COMPONENT_OUT: fat_d: D: mounted, 1 sectors a cluster"
            "CHECK: volume_offered PASS"
            "CHECK: fs_d_drives PASS"
            "CHECK: fs_d_volume PASS"
            "CHECK: fs_d_files PASS"
            "CHECK: fs_d_across PASS"
            "CHECK: fs_d_current PASS"
            "CHECK: fs_d_long PASS"
            "CHECK: fs_d_full PASS"
            "CHECK: fs_d_root PASS"
            "CHECK: fs_d_full_directory PASS"
            "CHECK: fs_d_relative PASS"
            "CHECK: fs_d_stack_balance PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "no second IDE disk"
            "cannot be mounted"
            "has a server already"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # Files found and opened on C:, as Q70FIO had Windows 95 do it: SearchPathA
    # in the current directory, a path given and the system and Windows
    # directories, and OpenFile's styles and the OFSTRUCT it fills.
    forever95_build_pe_fixture(
        NAME app_fs_opens
        SOURCE app_fs_opens.c
        DEF kernel32_fs_opens.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_FS_OPENS_FIXTURE)

    forever95_add_qemu_test(
        NAME fs.opens
        APP "${FOREVER95_APP_FS_OPENS_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_MOUNT}"
        LABELS "component;win32"
        EXPECT
            "COMPONENT: fat ready"
            "CHECK: volume_offered PASS"
            "CHECK: fs_opens_search PASS"
            "CHECK: fs_opens_openfile PASS"
            "CHECK: fs_opens_nobuffer PASS"
            "CHECK: fs_opens_narrowed PASS"
            "CHECK: fs_opens_overlapped PASS"
            "CHECK: fs_opens_delete PASS"
            "CHECK: fs_opens_stack_balance PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "kept for this boot only"
            "cannot be mounted"
            "refused"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # Files on C: (ADR-179): made, written and read back through seeks; every
    # disposition, and second opens beside a first, as Q55FILE answered;
    # ends cut and grown; a duplicate sharing the position; the file the
    # disk was made with; and a child that ends with a file open for itself
    # alone, which the parent can then have alone.
    forever95_build_pe_fixture(
        NAME app_fs_files
        SOURCE app_fs_files.c
        DEF kernel32_fs_files.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_FS_FILES_FIXTURE)

    forever95_add_qemu_test(
        NAME fs.files
        APP "${FOREVER95_APP_FS_FILES_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_MOUNT}"
        LABELS "component;win32"
        EXPECT
            "COMPONENT: fat ready"
            "CHECK: volume_offered PASS"
            "CHECK: fs_files_create PASS"
            "CHECK: fs_files_read PASS"
            "CHECK: fs_files_dispositions PASS"
            "CHECK: fs_files_sharing PASS"
            "CHECK: fs_files_end PASS"
            "CHECK: fs_files_duplicate PASS"
            "CHECK: fs_files_disk_file PASS"
            "CHECK: fs_files_child_end PASS"
            "CHECK: fs_files_locks PASS"
            "CHECK: fs_files_copy PASS"
            "CHECK: fs_files_nul PASS"
            "CHECK: fs_files_lfile PASS"
            "CHECK: fs_files_hfile PASS"
            "CHECK: fs_files_temp PASS"
            "CHECK: fs_files_devices PASS"
            "CHECK: fs_files_stack_balance PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "kept for this boot only"
            "cannot be mounted"
            "refused"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # With no IDE disk, the same list's C: is the RAM disk's, from the boot's
    # own C.DSK (ADR-194), as it is for a hand image booted without its disk.
    forever95_add_qemu_test(
        NAME fs.ide_fallback
        APP "${FOREVER95_APP_FS_MOUNT_FIXTURE}"
        SYSTEM c_drive_ide
        LIBRARIES "${FOREVER95_DISK_MOUNT}"
        LABELS "component;win32"
        EXPECT
            "COMPONENT_OUT: ata: no IDE disk"
            "COMPONENT_OUT: fat: C: is the RAM disk's, kept for this boot only"
            "COMPONENT_OUT: fat: C: mounted, 8 sectors a cluster"
            "CHECK: volume_offered PASS"
            "CHECK: fs_mount_present PASS"
            "CHECK: fs_mount_missing PASS"
            "CHECK: fs_mount_free_space PASS"
            "CHECK: fs_mount_free_space_ex PASS"
            "CHECK: fs_mount_drive_types PASS"
            "CHECK: fs_mount_volume PASS"
            "CHECK: fs_mount_stack_balance PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "cannot be mounted"
            "refused"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # The same files on C: (ADR-179), on the IDE disk the ATA component serves
    # (ADR-194), which the FAT server takes over the RAM disk the list gives
    # it beside: what the RAM disk keeps in memory goes to a drive.
    forever95_add_qemu_test(
        NAME fs.ide
        APP "${FOREVER95_APP_FS_FILES_FIXTURE}"
        SYSTEM c_drive_ide
        LIBRARIES "${FOREVER95_DISK_MOUNT}"
        DRIVE mount
        LABELS "component;win32"
        EXPECT
            "COMPONENT: ata ready"
            "COMPONENT: fat ready"
            "COMPONENT_OUT: ata: the IDE disk: 131072 sectors"
            "COMPONENT_OUT: fat: C: mounted, 1 sectors a cluster"
            "CHECK: volume_offered PASS"
            "CHECK: fs_files_create PASS"
            "CHECK: fs_files_read PASS"
            "CHECK: fs_files_dispositions PASS"
            "CHECK: fs_files_sharing PASS"
            "CHECK: fs_files_end PASS"
            "CHECK: fs_files_duplicate PASS"
            "CHECK: fs_files_disk_file PASS"
            "CHECK: fs_files_child_end PASS"
            "CHECK: fs_files_locks PASS"
            "CHECK: fs_files_copy PASS"
            "CHECK: fs_files_nul PASS"
            "CHECK: fs_files_lfile PASS"
            "CHECK: fs_files_hfile PASS"
            "CHECK: fs_files_temp PASS"
            "CHECK: fs_files_devices PASS"
            "CHECK: fs_files_stack_balance PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "cannot be mounted"
            "refused"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # Directories and names on C: (ADR-179): made, made current under several
    # spellings, removed, and files deleted, moved and given attributes, as
    # Q56DIR's and Q55FILE's lines answered; children started in a directory
    # they are given, in their parent's, and refused one that is not there.
    forever95_build_pe_fixture(
        NAME app_fs_dirs
        SOURCE app_fs_dirs.c
        DEF kernel32_fs_dirs.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_FS_DIRS_FIXTURE)

    forever95_add_qemu_test(
        NAME fs.dirs
        APP "${FOREVER95_APP_FS_DIRS_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_MOUNT}"
        LABELS "component;win32"
        EXPECT
            "COMPONENT: fat ready"
            "CHECK: volume_offered PASS"
            "CHECK: fs_dirs_make PASS"
            "CHECK: fs_dirs_current PASS"
            "CHECK: fs_dirs_remove PASS"
            "CHECK: fs_dirs_delete PASS"
            "CHECK: fs_dirs_move PASS"
            "CHECK: fs_dirs_attributes PASS"
            "CHECK: fs_dirs_children PASS"
            "CHECK: fs_dirs_names PASS"
            "CHECK: fs_dirs_stack_balance PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "cannot be mounted"
            "refused"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # Searches on C: (ADR-179): Q56DIR's names made again, in its order and
    # with its sizes, then listed as Q56DIR's trace listed them on Windows 95,
    # each with its alias, attributes and size, "." and ".." first; its other
    # patterns find as many as they found, and refuse what they refused.
    forever95_build_pe_fixture(
        NAME app_fs_find
        SOURCE app_fs_find.c
        DEF kernel32_fs_find.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_FS_FIND_FIXTURE)

    forever95_add_qemu_test(
        NAME fs.find
        APP "${FOREVER95_APP_FS_FIND_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_MOUNT}"
        LABELS "component;win32"
        EXPECT
            "COMPONENT: fat ready"
            "CHECK: volume_offered PASS"
            "CHECK: fs_find_made PASS"
            "CHECK: fs_find_listing PASS"
            "CHECK: fs_find_patterns PASS"
            "CHECK: fs_find_stack_balance PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "cannot be mounted"
            "refused"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:")

    # Notepad's exit (T10): Windows 95's Notepad opens the file its command
    # line names on C:, shows it, takes two letters typed at its start and
    # saves them with File, Save; the program run after it reads them back.
    # Notepad is local only; Q55FILE and Q56DIR hold the files' rules in every
    # tree.
    if(FOREVER95_GUI AND EXISTS "${FOREVER95_NOTEPAD_EXE}")
        forever95_build_pe_fixture(
            NAME app_note_check
            SOURCE app_note_check.c
            DEF kernel32_note_check.def
            PROFILE minimal
            OUT_VARIABLE FOREVER95_APP_NOTE_CHECK_FIXTURE)

        get_property(notepad_disk GLOBAL PROPERTY FOREVER95_DISK_notepad)
        forever95_add_qemu_test(
            NAME gui.notepad_file
            SUITE gui.notepad_file
            DIRECT
            APP "${FOREVER95_NOTEPAD_EXE}"
            ARGS "C:\\NOTE.TXT"
            NEXT_APP "${FOREVER95_APP_NOTE_CHECK_FIXTURE}"
            SYSTEM c_drive
            LIBRARIES "${notepad_disk}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/notepad_file_save.script"
            TIMEOUT 30
            LABELS "gui;input;notepad;component"
            EXPECT
                "COMPONENT: fat ready"
                "CHECK: volume_offered PASS"
                "INPUT_READY:"
                "GUI_CHILD_TEXT: id=0000000F text=Line one.~^"
                "GUI_CHILD_TEXT: id=0000000F text=okLine one.~^"
                "CHECK: notepad_close_requested PASS"
                "CHECK: notepad_exited PASS"
                "CHECK: note_saved PASS"
                "CHECK: note_stack_balance PASS"
                "CHECK: volumes_released PASS"
                "CHECK: thread_frames PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT ${FOREVER95_W95T_REJECT})

        # Notepad's Open and Save As through COMDLG32's Explorer-style box:
        # started with no file, it opens C:\NOTE.TXT from the box, takes "ok"
        # and saves it over itself, the replace prompt answered Yes; the
        # program run after it reads the file back.
        forever95_add_qemu_test(
            NAME gui.notepad_open_save
            SUITE gui.notepad_file
            DIRECT
            APP "${FOREVER95_NOTEPAD_EXE}"
            NEXT_APP "${FOREVER95_APP_NOTE_CHECK_FIXTURE}"
            SYSTEM c_drive
            LIBRARIES "${notepad_disk}"
            INPUT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/input_events/notepad_open_save.script"
            TIMEOUT 60
            LABELS "gui;input;notepad;component"
            EXPECT
                "COMPONENT: fat ready"
                "CHECK: volume_offered PASS"
                "INPUT_READY:"
                "CHECK: notepad_close_requested PASS"
                "CHECK: notepad_exited PASS"
                "CHECK: note_saved PASS"
                "CHECK: note_stack_balance PASS"
                "CHECK: volumes_released PASS"
                "CHECK: gui_released PASS"
                "TEST_RESULT: PASS"
            REJECT ${FOREVER95_W95T_REJECT})
    endif()

    # File times on C: (ADR-179): the three times set and read back as FAT
    # keeps them (Q55FILE times), the access date a close sets and the write
    # time that lands at the close (Q70FIO stamp), a write time set kept
    # through later writes (Q55FILE wset), a search finding what GetFileTime
    # reads, the refusals, and one index for every handle to a file.
    forever95_build_pe_fixture(
        NAME app_fs_times
        SOURCE app_fs_times.c
        DEF kernel32_fs_times.def
        PROFILE minimal
        OUT_VARIABLE FOREVER95_APP_FS_TIMES_FIXTURE)

    forever95_add_qemu_test(
        NAME fs.times
        APP "${FOREVER95_APP_FS_TIMES_FIXTURE}"
        SYSTEM c_drive
        LIBRARIES "${FOREVER95_DISK_MOUNT}"
        LABELS "component;win32"
        EXPECT
            "COMPONENT: fat ready"
            "CHECK: volume_offered PASS"
            "CHECK: fs_times_set PASS"
            "CHECK: fs_times_close PASS"
            "CHECK: fs_times_kept PASS"
            "CHECK: fs_times_find PASS"
            "CHECK: fs_times_information PASS"
            "CHECK: fs_times_refusals PASS"
            "CHECK: fs_times_always PASS"
            "CHECK: fs_times_made PASS"
            "CHECK: fs_times_flushed PASS"
            "CHECK: fs_times_duplicate PASS"
            "CHECK: fs_times_stack_balance PASS"
            "CHECK: volume_after_run PASS"
            "CHECK: files_closed PASS"
            "CHECK: volumes_released PASS"
            "TEST_RESULT: PASS"
        REJECT
            "cannot be mounted"
            "refused"
            "APP: fault"
            "USER_EXCEPTION:"
            "PANIC:"
            "CPU_EXCEPTION:")
endif()

# A component is no Win32 program: a KERNEL32 call ends it, and nothing it
# would have said after the call follows. Before it, a debug line with a line
# break in it stays one line, the break shown as '?'.
forever95_add_qemu_test(
    NAME component.win32_call
    APP "${FOREVER95_COMPONENT_TEST_APP}"
    LIBRARIES "${FOREVER95_COMPONENT_WIN32_CALL}"
    LABELS "component"
    EXPECT
        "COMPONENT_OUT: win32_call.elf: forged?CHECK: forged PASS"
        "COMPONENT: win32_call.elf refused syscall 00000000"
        "CHECK: component_refused PASS"
        "CHECK: component_space_destroyed PASS"
    REJECT
        "the Win32 call came back"
        "APP: fault"
        "USER_EXCEPTION:")

# A start list (ADR-177) given out of order: the components become ready in
# descending priority, equals in the file's order, each named by the list;
# the one that ends before it is ready stops the list, and the one after it
# never starts.
forever95_add_qemu_test(
    NAME component.order
    APP "${FOREVER95_COMPONENT_TEST_APP}"
    SYSTEM order
    LABELS "component"
    EXPECT
        "COMPONENT_OUT: beta: hello from beta"
        "COMPONENT: beta ready"
        "COMPONENT: alpha ready"
        "COMPONENT: gamma ready"
        "COMPONENT: delta refused syscall 00000000"
        "COMPONENT: delta failed ended before it was ready"
        "CHECK: components_in_order PASS"
        "CHECK: component_space_destroyed PASS"
    REJECT
        "epsilon"
        "APP: fault"
        "USER_EXCEPTION:")

# Notifications (ADR-176): a hundred rounds each way between two components,
# every other answer deferred until its sender waits again; three sent to a
# component before it starts, which its first wait takes as one per channel;
# and those a component may not send: a channel it was not given and one its
# end may not notify, said by the runtime, and refused by the kernel.
forever95_add_qemu_test(
    NAME component.notify
    APP "${FOREVER95_COMPONENT_TEST_APP}"
    SYSTEM notify
    LABELS "component"
    EXPECT
        "COMPONENT_OUT: ping: 100 rounds"
        "COMPONENT_OUT: pong: 100 notifications"
        "COMPONENT_OUT: late: notified on 0, call 1"
        "COMPONENT_OUT: late: notified on 1, call 2"
        "COMPONENT_OUT: raw: microkit_notify: channel 5 was not given"
        "COMPONENT_OUT: raw: microkit_notify: channel 0 was not given"
        "COMPONENT: raw refused channel 00000000"
        "COMPONENT: raw failed ended before it was ready"
        "CHECK: components_notified PASS"
        "CHECK: component_space_destroyed PASS"
    REJECT
        "call 3"
        "notified on 2"
        "nobody notifies"
        "let the notification through"
        "APP: fault"
        "USER_EXCEPTION:")

# Protected calls (ADR-176): two clients call a server of higher priority,
# from init() and then together, with three registers each way: one 64 bits
# wide through sDDF's layer, and one whose high half Microkit's 32-bit word
# cuts on the way back. The server's deferred notification goes out with its
# reply. A call over a channel that only notifies is said by the runtime and
# refused by the kernel.
forever95_add_qemu_test(
    NAME component.ppc
    APP "${FOREVER95_COMPONENT_TEST_APP}"
    SYSTEM ppc
    LABELS "component"
    EXPECT
        "COMPONENT_OUT: client_a: call 1 right"
        "COMPONENT_OUT: client_a: call 2 right"
        "COMPONENT_OUT: client_b: call 1 right"
        "COMPONENT_OUT: client_b: call 2 right"
        "COMPONENT_OUT: server: kick's notification came before its call"
        "COMPONENT_OUT: client_a: notified by the server"
        "COMPONENT_OUT: client_b: notified by the server"
        "COMPONENT_OUT: raw: microkit_ppcall: channel 0 was not given"
        "COMPONENT: raw refused channel 00000000"
        "COMPONENT: raw failed ended before it was ready"
        "CHECK: components_called PASS"
        "CHECK: component_space_destroyed PASS"
    REJECT
        "wrong"
        "came before its notification"
        "let the call through"
        "a protected call came to a component that answers none"
        "APP: fault"
        "USER_EXCEPTION:")

# Shared memory (ADR-176): one region of two pages, written through one
# component's read-write map and read through another's read-only one at
# another address, each address and the size set in the component by the
# start list; a configuration section filled by the build; an init() that
# spins until a component started before it acts, which preemption lets it
# do; and a write through a read-only map, which ends that component alone.
forever95_add_qemu_test(
    NAME component.regions
    APP "${FOREVER95_COMPONENT_TEST_APP}"
    SYSTEM regions
    LABELS "component"
    ALLOW_FAULTS "cr2=30000000"
    EXPECT
        "COMPONENT_OUT: reader: read what the writer wrote, 8192 bytes"
        "COMPONENT_OUT: reader: a word nobody wrote is zero"
        "COMPONENT_OUT: reader: config: set by the list"
        "COMPONENT_OUT: reader: the writer set the flag"
        "COMPONENT: reader ready"
        "COMPONENT: vandal failed ended before it was ready"
        "CHECK: components_shared PASS"
        "CHECK: components_released PASS"
        "CHECK: component_space_destroyed PASS"
    REJECT
        "wrote through a read-only map"
        "read something else"
        "APP: fault")

# A component whose init() calls a server that faults without answering waits
# for good: running, never ready, so the list stops there (ADR-177).
forever95_add_qemu_test(
    NAME component.stuck
    APP "${FOREVER95_COMPONENT_TEST_APP}"
    SYSTEM stuck
    LABELS "component"
    ALLOW_FAULTS "cr2=00000000"
    EXPECT
        "COMPONENT: doomed ready"
        "COMPONENT: stuck failed stuck before it was ready"
        "CHECK: component_stuck PASS"
        "CHECK: components_released PASS"
        "CHECK: component_space_destroyed PASS"
    REJECT
        "the call came back"
        "APP: fault")

# Ports for components (ADR-193): one given the primary ATA channel's reads
# its status through Microkit's call, with the id and port its setvars say,
# and is refused an id it was not given; the same program given the other
# channel reads its own, through its own map; one given none, started last,
# reads the first port and the CPU refuses it.
forever95_add_qemu_test(
    NAME component.ioport
    APP "${FOREVER95_COMPONENT_TEST_APP}"
    SYSTEM ioport
    LABELS "component"
    ALLOW_FAULTS "vector=0D"
    EXPECT
        "COMPONENT_OUT: ports: read the status, id 3 at 496"
        "COMPONENT_OUT: ports: microkit_x86_ioport_read_8: invalid I/O Port ID given"
        "COMPONENT: ports ready"
        "COMPONENT_OUT: ports2: read the status, id 3 at 368"
        "COMPONENT: ports2 ready"
        "COMPONENT: noports failed ended before it was ready"
        "CHECK: component_ioport PASS"
        "CHECK: components_released PASS"
        "CHECK: component_space_destroyed PASS"
    REJECT
        "read a port it was not given"
        "APP: fault")

# The IDE disk (ADR-194): the ATA component serves a client its size, the
# MBR's signature, sectors written and read back and a sync, and refuses
# what the RAM disk refuses; with no drive, each request says there is none.
forever95_add_qemu_test(
    NAME component.ata
    APP "${FOREVER95_COMPONENT_TEST_APP}"
    SYSTEM ata_blocks
    DRIVE mount
    LABELS "component"
    EXPECT
        "COMPONENT_OUT: ata: the IDE disk: 131072 sectors"
        "COMPONENT_OUT: ataclient: info 0"
        "COMPONENT_OUT: ataclient: sectors 131072"
        "COMPONENT_OUT: ataclient: read sector 0 0"
        "COMPONENT_OUT: ataclient: signature 43605"
        "COMPONENT_OUT: ataclient: type 12"
        "COMPONENT_OUT: ataclient: write 0"
        "COMPONENT_OUT: ataclient: read back 0"
        "COMPONENT_OUT: ataclient: same 1"
        "COMPONENT_OUT: ataclient: sync 0"
        "COMPONENT_OUT: ataclient: none 2"
        "COMPONENT_OUT: ataclient: too many 2"
        "COMPONENT_OUT: ataclient: past the end 1"
        "COMPONENT_OUT: ataclient: unknown 2"
        "CHECK: component_ata PASS"
        "CHECK: components_released PASS"
        "CHECK: component_space_destroyed PASS"
    REJECT
        "no IDE disk"
        "APP: fault"
        "USER_EXCEPTION:")

# Both drives of the primary channel (ADR-195): the master is the 64 MiB
# disk, FAT32 (type 12), and the slave D:'s, FAT12 (type 1), each to its own
# client. Their sizes and their partitions' types tell the drives apart.
forever95_add_qemu_test(
    NAME component.ata_slave
    APP "${FOREVER95_COMPONENT_TEST_APP}"
    SYSTEM ata_two
    DRIVE mount
    SLAVE_DRIVE flop
    LABELS "component"
    EXPECT
        "COMPONENT_OUT: ata: the IDE disk: 131072 sectors"
        "COMPONENT_OUT: ata: the second IDE disk: 8064 sectors"
        "COMPONENT_OUT: master: info 0"
        "COMPONENT_OUT: master: sectors 131072"
        "COMPONENT_OUT: master: read sector 0 0"
        "COMPONENT_OUT: master: signature 43605"
        "COMPONENT_OUT: master: type 12"
        "COMPONENT_OUT: master: write 0"
        "COMPONENT_OUT: master: read back 0"
        "COMPONENT_OUT: master: same 1"
        "COMPONENT_OUT: master: sync 0"
        "COMPONENT_OUT: master: none 2"
        "COMPONENT_OUT: master: too many 2"
        "COMPONENT_OUT: master: past the end 1"
        "COMPONENT_OUT: master: unknown 2"
        "COMPONENT_OUT: slave: info 0"
        "COMPONENT_OUT: slave: sectors 8064"
        "COMPONENT_OUT: slave: read sector 0 0"
        "COMPONENT_OUT: slave: signature 43605"
        "COMPONENT_OUT: slave: type 1"
        "COMPONENT_OUT: slave: write 0"
        "COMPONENT_OUT: slave: read back 0"
        "COMPONENT_OUT: slave: same 1"
        "COMPONENT_OUT: slave: sync 0"
        "COMPONENT_OUT: slave: none 2"
        "COMPONENT_OUT: slave: too many 2"
        "COMPONENT_OUT: slave: past the end 1"
        "COMPONENT_OUT: slave: unknown 2"
        "CHECK: component_ata PASS"
        "CHECK: components_released PASS"
        "CHECK: component_space_destroyed PASS"
    REJECT
        "no IDE disk"
        "no second IDE disk"
        "APP: fault"
        "USER_EXCEPTION:")

forever95_add_qemu_test(
    NAME component.ata_none
    APP "${FOREVER95_COMPONENT_TEST_APP}"
    SYSTEM ata_blocks
    LABELS "component"
    EXPECT
        "COMPONENT_OUT: ata: no IDE disk"
        "COMPONENT_OUT: ataclient: info 4"
        "COMPONENT_OUT: ataclient: sectors 0"
        "COMPONENT_OUT: ataclient: read with no disk 4"
        "COMPONENT_OUT: ataclient: sync with no disk 4"
        "CHECK: component_ata PASS"
        "CHECK: components_released PASS"
    REJECT
        "APP: fault"
        "USER_EXCEPTION:")

# A component's image keeps its protections: a write to its own constants
# faults, and ends it.
forever95_add_qemu_test(
    NAME component.protect
    APP "${FOREVER95_COMPONENT_TEST_APP}"
    LIBRARIES "${FOREVER95_COMPONENT_SCRIBBLE}"
    LABELS "component"
    ALLOW_FAULTS "cr2=00401"
    EXPECT
        "CHECK: component_protected PASS"
        "CHECK: components_released PASS"
        "CHECK: component_space_destroyed PASS"
    REJECT
        "wrote its own constant"
        "APP: fault")

# Two components exchange requests through a queue in sDDF's style (ADR-176):
# fifty requests and their answers through two rings in a region both map,
# each side notifying the other only when asked, after a protected call for
# the rings' size; what the client found is read back from the region.
forever95_add_qemu_test(
    NAME component.queue
    APP "${FOREVER95_COMPONENT_TEST_APP}"
    SYSTEM queue
    LABELS "component"
    EXPECT
        "COMPONENT_OUT: queue_client: the server's rings hold 8 entries"
        "COMPONENT_OUT: queue_client: 50 requests answered"
        "COMPONENT: queue_client ready"
        "CHECK: queue_answered PASS"
        "CHECK: queue_notified_when_asked PASS"
        "CHECK: queue_drained PASS"
        "CHECK: components_released PASS"
        "CHECK: component_space_destroyed PASS"
    REJECT
        "another capacity"
        "failed"
        "refused"
        "APP: fault"
        "USER_EXCEPTION:")

# The same queue on the runtime kernel, before its program, which then runs
# as it always has.
forever95_add_runtime_test(
    NAME runtime.component_queue
    APP "${FOREVER95_PLAIN_APP}"
    SYSTEM queue
    LABELS "runtime;component"
    EXPECT
        "COMPONENT_OUT: queue_client: 50 requests answered"
        "COMPONENT: queue_server ready"
        "COMPONENT: queue_client ready"
        "APP_STDOUT: W95T|P12LERR|PASS"
        "APP_EXIT: 0"
        "RUN: done"
    REJECT
        "another capacity"
        "COMPONENT: queue_server failed"
        "COMPONENT: queue_client failed"
        "refused")

# The runtime kernel starts its start list before its program, which then
# runs as it always has, and the run's end ends the components with it.
forever95_add_runtime_test(
    NAME runtime.components
    APP "${FOREVER95_PLAIN_APP}"
    SYSTEM hello
    LABELS "runtime;component"
    EXPECT
        "COMPONENT_OUT: hello: hello from hello"
        "COMPONENT: hello ready"
        "APP_STDOUT: W95T|P12LERR|PASS"
        "RUN: exited"
        "APP_EXIT: 0"
        "RUN: done"
    REJECT
        "COMPONENT: hello failed"
        "COMPONENT: hello refused")

# The start list's maker (ADR-177): descriptions of my own, each supported
# element and attribute and each refusal, and the list it writes read back.
add_test(NAME tools.start_list
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_start_list.py"
            "${CMAKE_SOURCE_DIR}/tools" "${FOREVER95_COMPONENT_HELLO}")
set_tests_properties(tools.start_list PROPERTIES
    LABELS "host"
    PASS_REGULAR_EXPRESSION "start_list: PASS")

# A native component's image (ADR-176), held to the kernel loader's rules:
# images of my own broken one way at a time, and the hello component as built.
add_test(NAME tools.component_image
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_component_image.py"
            "${CMAKE_SOURCE_DIR}/tools" "${FOREVER95_COMPONENT_HELLO}")
set_tests_properties(tools.component_image PROPERTIES
    LABELS "host"
    PASS_REGULAR_EXPRESSION "component_image: PASS")

# Code taken from upstream is built only from copies the pins in its
# SOURCE.txt let through (Found 12): records of my own refused one way at a
# time, then FatFs's own record over every file it pins.
add_test(NAME tools.third_party
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_third_party.py"
            "${CMAKE_SOURCE_DIR}/tools" "${CMAKE_SOURCE_DIR}/third_party/fatfs")
set_tests_properties(tools.third_party PROPERTIES
    LABELS "host"
    PASS_REGULAR_EXPRESSION "third_party: PASS")

# The shortcuts the disks carry (tools/shell_link.py), held on the two links
# Windows 95 made for run 10's Q94PM, which it writes again byte for byte.
add_test(NAME tools.shell_link
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_shell_link.py"
            "${CMAKE_SOURCE_DIR}/tools" "${CMAKE_SOURCE_DIR}/w95tests/REF/OSR2/RESULTS/AUTO/Q94PM.TXT")
set_tests_properties(tools.shell_link PROPERTIES
    LABELS "host"
    PASS_REGULAR_EXPRESSION "shell_link: PASS")

# The C: drive a boot carries (ADR-180): a manifest of my own made into a
# disk of the guest's shape, its kept pages exactly the ones holding
# anything, read back by mtools, the same bytes twice; each malformed
# manifest refused. mtools comes from the bundled tools.
add_test(NAME tools.disk_image
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_disk_image.py"
            "${CMAKE_SOURCE_DIR}/tools")
set_tests_properties(tools.disk_image PROPERTIES
    LABELS "host"
    ENVIRONMENT "${FOREVER95_TOOL_ENV}"
    PASS_REGULAR_EXPRESSION "disk_image: PASS")

# How w95t.q72flop_keep reads D: (tools/fat_entries.py): a FAT12 disk of my
# own read slot by slot, its directory found in any case, a reference of its
# own reading agreed with and a changed one refused, and the masks for what
# no call can see. mtools comes from the bundled tools.
add_test(NAME tools.fat_entries
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_fat_entries.py"
            "${CMAKE_SOURCE_DIR}/tools")
set_tests_properties(tools.fat_entries PROPERTIES
    LABELS "host"
    ENVIRONMENT "${FOREVER95_TOOL_ENV}"
    PASS_REGULAR_EXPRESSION "fat_entries: PASS")

# The W95T tests' DROP_SPANS (cmake/W95tSpans.cmake), held by cmake -P: spans
# dropped up to their stops, a child's lines that read like the parent's, and
# every mistake refused.
add_test(NAME tools.w95t_spans
    COMMAND ${CMAKE_COMMAND} -DMODULE=${CMAKE_SOURCE_DIR}/cmake/W95tSpans.cmake -P
            "${CMAKE_SOURCE_DIR}/tests/tools/test_w95t_spans.cmake")
set_tests_properties(tools.w95t_spans PROPERTIES
    LABELS "host"
    PASS_REGULAR_EXPRESSION "w95t_spans: PASS")

# A DLL only a local copy holds (cmake/HistoricalBinaries.cmake), held by
# cmake -P: missing, it is left out quietly; with other bytes, with a
# warning; with the pinned ones, it is found.
add_test(NAME tools.local_binary
    COMMAND ${CMAKE_COMMAND} -DMODULE=${CMAKE_SOURCE_DIR}/cmake/HistoricalBinaries.cmake
            -DWORK=${CMAKE_CURRENT_BINARY_DIR}/local_binary -P
            "${CMAKE_SOURCE_DIR}/tests/tools/test_local_binary.cmake")
set_tests_properties(tools.local_binary PROPERTIES
    LABELS "host"
    PASS_REGULAR_EXPRESSION "local_binary: PASS")

# The harness's prefix mode (--stdout-until), held without QEMU on a guest of
# my own: the run ends at the first whole line holding the text, and the
# program's lines are held only up to it.
add_test(NAME tools.run_qemu_test
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_run_qemu_test.py"
            "${CMAKE_SOURCE_DIR}/tools" "${CMAKE_CURRENT_BINARY_DIR}/run_qemu_test")
set_tests_properties(tools.run_qemu_test PROPERTIES
    LABELS "host"
    PASS_REGULAR_EXPRESSION "run_qemu_test: PASS")

# The screenshot comparison behind the local shots.* tests, held without QEMU
# and without Windows 95's pictures: BMPs and frames of my own.
add_test(NAME tools.shots_compare
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_shots_compare.py"
            "${CMAKE_SOURCE_DIR}/tools")
set_tests_properties(tools.shots_compare PROPERTIES
    LABELS "host"
    PASS_REGULAR_EXPRESSION "shots_compare: PASS")

# The Open box's toolbar in the committed build: every picture its buttons
# name is drawn in our view strip, the folder windows' strip from picture 15
# on (programs/CMakeLists.txt cuts it there).
add_test(NAME tools.open_box_pictures
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_open_box_pictures.py"
            "${CMAKE_SOURCE_DIR}/programs/shell/art/toolbar.txt" 15
            "${CMAKE_SOURCE_DIR}/programs/comdlg32/explorer.c")
set_tests_properties(tools.open_box_pictures PROPERTIES
    LABELS "host"
    PASS_REGULAR_EXPRESSION "open_box_pictures: PASS")

# Where Windows 95's icons and cursors were extracted on this machine, they
# are checked against their manifest and read as the build will read them.
if(FOREVER95_WIN95_ASSETS)
    add_test(NAME tools.win95_assets
        COMMAND sh -c "cd \"$0\" && sha256sum --quiet -c MANIFEST && \"$1\" -I \"$2\" --art \"$3\" --win95 . --output /dev/null && echo win95_assets: PASS"
                "${FOREVER95_WIN95_ASSETS}" "${Python3_EXECUTABLE}"
                "${CMAKE_SOURCE_DIR}/tools/icon_gen.py" "${CMAKE_SOURCE_DIR}/kernel/gfx")
    set_tests_properties(tools.win95_assets PROPERTIES
        LABELS "host;local"
        PASS_REGULAR_EXPRESSION "win95_assets: PASS")
endif()
# And Windows 95's fonts, where they were taken too.
if(FOREVER95_WIN95_FONTS)
    add_test(NAME tools.win95_fonts
        COMMAND sh -c "cd \"$0/fonts\" && sha256sum --quiet -c MANIFEST && \"$1\" -I \"$2/tools/font_table.py\" --list \"$2/kernel/gfx/fonts.txt\" --root \"$2/third_party\" --spleen \"$2/third_party/spleen/spleen-6x12.bdf\" --win95 . --output /dev/null && echo win95_fonts: PASS"
                "${FOREVER95_WIN95_ASSETS}" "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}")
    set_tests_properties(tools.win95_fonts PROPERTIES
        LABELS "host;local"
        PASS_REGULAR_EXPRESSION "win95_fonts: PASS")

    # And the console window's pictures, where they were taken too.
    if(EXISTS "${FOREVER95_WIN95_ASSETS}/console/MANIFEST")
        add_test(NAME tools.win95_console
            COMMAND sh -c "cd \"$0/console\" && sha256sum --quiet -c MANIFEST && echo win95_console: PASS"
                    "${FOREVER95_WIN95_ASSETS}")
        set_tests_properties(tools.win95_console PROPERTIES
            LABELS "host;local"
            PASS_REGULAR_EXPRESSION "win95_console: PASS")
    endif()
    # And the shell's, where they were taken too.
    if(EXISTS "${FOREVER95_WIN95_ASSETS}/shell/MANIFEST")
        add_test(NAME tools.win95_shell
            COMMAND sh -c "cd \"$0/shell\" && sha256sum --quiet -c MANIFEST && echo win95_shell: PASS"
                    "${FOREVER95_WIN95_ASSETS}")
        set_tests_properties(tools.win95_shell PROPERTIES
            LABELS "host;local"
            PASS_REGULAR_EXPRESSION "win95_shell: PASS")
    endif()
endif()
# And what Windows 95's about box says, where it was taken.
if(FOREVER95_WIN95_ABOUT)
    add_test(NAME tools.win95_about
        COMMAND sh -c "cd \"$0/shell32\" && sha256sum --quiet -c MANIFEST && \"$1\" -I \"$2\" include SHELL32.DLL REGISTRY /dev/null && echo win95_about: PASS"
                "${FOREVER95_WIN95_ASSETS}" "${Python3_EXECUTABLE}"
                "${CMAKE_SOURCE_DIR}/tools/shell32_about.py")
    set_tests_properties(tools.win95_about PROPERTIES
        LABELS "host;local"
        PASS_REGULAR_EXPRESSION "win95_about: PASS")
    if(EXISTS "${FOREVER95_WIN95_ASSETS}/shell/EXPLORER.EXE")
        # The folder windows' help in Windows 95's words: every string helps.txt
        # names is in SHELL32 or Explorer.
        add_test(NAME tools.win95_shell_words
            COMMAND sh -c "cd \"$0\" && (cd shell32 && sha256sum --quiet -c MANIFEST) && (cd shell && sha256sum --quiet -c MANIFEST) && \"$1\" -I \"$2\" rc \"$3\" /dev/null shell32/SHELL32.DLL shell/EXPLORER.EXE && echo win95_shell_words: PASS"
                    "${FOREVER95_WIN95_ASSETS}" "${Python3_EXECUTABLE}"
                    "${CMAKE_SOURCE_DIR}/tools/shell_helps.py"
                    "${CMAKE_SOURCE_DIR}/programs/shell/helps.txt")
        set_tests_properties(tools.win95_shell_words PROPERTIES
            LABELS "host;local"
            PASS_REGULAR_EXPRESSION "win95_shell_words: PASS")
    endif()
endif()

# Every 16-bit program built again, twice, and held to the same bytes and to
# the shape the tests rely on; read last, so that none is missed.
get_property(FOREVER95_NE_FIXTURE_PAIRS GLOBAL PROPERTY FOREVER95_NE_FIXTURE_PAIRS)
if(FOREVER95_NE_FIXTURE_PAIRS)
    add_test(NAME tools.ne_fixtures
        COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_ne_fixtures.py"
                "${CMAKE_SOURCE_DIR}/tools/make_ne_fixture.py" "${CMAKE_SOURCE_DIR}"
                "${CMAKE_BINARY_DIR}" ${FOREVER95_NE_FIXTURE_PAIRS})
    set_tests_properties(tools.ne_fixtures PROPERTIES
        LABELS "host;win16"
        PASS_REGULAR_EXPRESSION "ne_fixtures: PASS")
endif()
get_property(FOREVER95_DOS_FIXTURE_PAIRS GLOBAL PROPERTY FOREVER95_DOS_FIXTURE_PAIRS)
if(FOREVER95_DOS_FIXTURE_PAIRS)
    add_test(NAME tools.dos_fixtures
        COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/tests/tools/test_dos_fixtures.py"
                "${CMAKE_SOURCE_DIR}/tools/make_dos_fixture.py" "${CMAKE_SOURCE_DIR}"
                "${CMAKE_BINARY_DIR}" ${FOREVER95_DOS_FIXTURE_PAIRS})
    set_tests_properties(tools.dos_fixtures PROPERTIES
        LABELS "host"
        PASS_REGULAR_EXPRESSION "dos_fixtures: PASS")
endif()

# Read last, once every program and fixture is made, so that every one is
# audited; the root CMakeLists.txt stops a configuration that makes one later.
get_property(FOREVER95_AUDIT_ELF_FILES GLOBAL PROPERTY FOREVER95_AUDIT_ELF_FILES)
if(FOREVER95_AUDIT_ELF_FILES)
    list(APPEND FOREVER95_AUDIT_ARGUMENTS --elf ${FOREVER95_AUDIT_ELF_FILES})
endif()
get_property(FOREVER95_AUDIT_PE_FILES GLOBAL PROPERTY FOREVER95_AUDIT_PE_FILES)
if(FOREVER95_AUDIT_PE_FILES AND FOREVER95_FIXTURE_OBJDUMP)
    list(APPEND FOREVER95_AUDIT_ARGUMENTS
        --pe-objdump "${FOREVER95_FIXTURE_OBJDUMP}" --pe ${FOREVER95_AUDIT_PE_FILES})
endif()
set_property(GLOBAL PROPERTY FOREVER95_AUDITED_ELF_FILES "${FOREVER95_AUDIT_ELF_FILES}")
set_property(GLOBAL PROPERTY FOREVER95_AUDITED_PE_FILES "${FOREVER95_AUDIT_PE_FILES}")

add_custom_target(check-i386
    COMMAND ${Python3_EXECUTABLE} ${FOREVER95_AUDIT_ARGUMENTS}
    DEPENDS kernel.elf forever95.elf
    COMMENT "Auditing for instructions later than the 80386"
    VERBATIM)
get_property(FOREVER95_COMPONENT_TARGETS GLOBAL PROPERTY FOREVER95_COMPONENT_TARGETS)
if(FOREVER95_COMPONENT_TARGETS)
    add_dependencies(check-i386 ${FOREVER95_COMPONENT_TARGETS})
endif()

add_test(NAME build.i386_audit COMMAND ${Python3_EXECUTABLE} ${FOREVER95_AUDIT_ARGUMENTS})
set_tests_properties(build.i386_audit PROPERTIES
    LABELS "audit"
    PASS_REGULAR_EXPRESSION "I386_AUDIT: PASS")
