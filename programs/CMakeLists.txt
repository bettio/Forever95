# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# Our own Win32 programs, which the boot image carries beside the programs it
# runs. A windowed one is built only where there is a window system to run it.

# What our programs of the network share with the kernel and the network process.
set(network_call_headers
    "${CMAKE_CURRENT_SOURCE_DIR}/netcall/netcall.h"
    "${CMAKE_SOURCE_DIR}/components/include/forever95/net_call.h"
    "${CMAKE_SOURCE_DIR}/components/include/forever95/net_protocol.h"
    "${CMAKE_SOURCE_DIR}/components/include/forever95/net_terms.h")

# INIT.EXE, the runtime kernel's first program when a boot holds it (ADR-174).
# Its BITMAP 1 is the ribbon its boot window shows (ADR-800), drawn from the
# master at the window's own size on the white behind it.
set(init_made "${CMAKE_BINARY_DIR}/programs/init")
set(init_ribbon "${init_made}/ribbon.bmp")
set(ribbon_master "${CMAKE_SOURCE_DIR}/branding/svg/forever95.svg")
add_custom_command(
    OUTPUT "${init_ribbon}"
    COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/ribbon_bitmap.py"
            --master "${ribbon_master}" --width 144 --ground FFFFFF --out "${init_ribbon}"
    DEPENDS "${CMAKE_SOURCE_DIR}/tools/ribbon_bitmap.py" "${ribbon_master}"
    COMMENT "Drawing the boot window's ribbon"
    VERBATIM)
set(init_resources "${init_made}/init.rc")
forever95_write_if_changed("${init_resources}" "1 BITMAP \"${init_ribbon}\"\n")
forever95_build_program(
    NAME INIT.EXE
    DIRECTORY init
    CONSOLE
    SOURCES init.c calls.c dialog.c farewell.c hive.c keep.c keys.c log.c mount.c network.c
            progress.c step_time.c supervise.c text.c ../netcall/netcall.c ../netcall/settings.c
            ../wsock32/memory.c
    RESOURCES "${init_resources}"
    RESOURCE_INPUTS "${init_ribbon}"
    IMPORTS kernel32.def advapi32.def
    INCLUDES "${CMAKE_SOURCE_DIR}/components/include"
    HEADERS "${CMAKE_SOURCE_DIR}/components/include/forever95/registry_records.h"
            ${network_call_headers} "${CMAKE_CURRENT_SOURCE_DIR}/netcall/settings.h"
    OUT_VARIABLE init_program)
set(FOREVER95_INIT_PROGRAM "${init_program}" PARENT_SCOPE)

# VERSION.DLL, ours, in ring 3 (ADR-290). It reads version information from the
# files themselves. Carried as a file on C: and as a boot module, never in the
# kernel's image. It needs only KERNEL32, so both trees build it.
forever95_build_program(
    NAME VERSION.DLL
    DIRECTORY version
    LIBRARY
    EXPORTS version.def
    IMAGE_BASE 0x7FE60000
    ENTRY _DllMain@12
    SOURCES version.c stubs.c
    IMPORTS kernel32.def
    OUT_VARIABLE version_library)
set(FOREVER95_VERSION_LIBRARY "${version_library}" PARENT_SCOPE)

# IMM32.DLL, ours: no input method, as Windows 95 answers with none (ADR-855).
forever95_build_program(
    NAME IMM32.DLL
    DIRECTORY imm32
    LIBRARY
    EXPORTS imm32.def
    IMAGE_BASE 0x7FEA0000
    ENTRY _DllMain@12
    SOURCES imm32.c
    OUT_VARIABLE imm32_library)
set(FOREVER95_IMM32_LIBRARY "${imm32_library}" PARENT_SCOPE)

# MSVFW32.DLL, ours: no video codec, and no window for a video (ADR-855).
forever95_build_program(
    NAME MSVFW32.DLL
    DIRECTORY msvfw32
    LIBRARY
    EXPORTS msvfw32.def
    IMAGE_BASE 0x7FEB0000
    ENTRY _DllMain@12
    SOURCES msvfw32.c
    OUT_VARIABLE msvfw32_library)
set(FOREVER95_MSVFW32_LIBRARY "${msvfw32_library}" PARENT_SCOPE)

# DPLAYX.DLL, ours: DirectPlay with no network to play over (ADR-855).
forever95_build_program(
    NAME DPLAYX.DLL
    DIRECTORY dplayx
    LIBRARY
    EXPORTS dplayx.def
    IMAGE_BASE 0x7FEC0000
    ENTRY _DllMain@12
    SOURCES dplayx.c
    OUT_VARIABLE dplayx_library)
set(FOREVER95_DPLAYX_LIBRARY "${dplayx_library}" PARENT_SCOPE)

# DINPUT.DLL, ours: there to be found, DirectInput not built (ADR-855).
forever95_build_program(
    NAME DINPUT.DLL
    DIRECTORY dinput
    LIBRARY
    EXPORTS dinput.def
    IMAGE_BASE 0x7FED0000
    ENTRY _DllMain@12
    SOURCES dinput.c
    OUT_VARIABLE dinput_library)
set(FOREVER95_DINPUT_LIBRARY "${dinput_library}" PARENT_SCOPE)

# WINSPOOL.DRV, ours, in ring 3: the calls MFC30 imports, as Windows 95 answers
# them with no printer (ADR-251). Carried as a file on C: and as a boot
# module, never in the kernel's image. It needs only KERNEL32, so both trees
# build it.
forever95_build_program(
    NAME WINSPOOL.DRV
    DIRECTORY winspool
    LIBRARY
    EXPORTS winspool.def
    IMAGE_BASE 0x7FE80000
    ENTRY _DllMain@12
    SOURCES winspool.c stubs.c
    IMPORTS kernel32.def
    OUT_VARIABLE winspool_library)
set(FOREVER95_WINSPOOL_LIBRARY "${winspool_library}" PARENT_SCOPE)

# WSOCK32.DLL, ours, in ring 3: Winsock 1.1 as Windows 95 has it (ADR-673,
# ADR-704), over the kernel's private call for the network. Carried as a file
# on C:, never in the kernel's image. It needs only KERNEL32, so both trees
# build it, where Windows 95's loads.
forever95_build_program(
    NAME WSOCK32.DLL
    DIRECTORY wsock32
    LIBRARY
    EXPORTS wsock32.def
    IMAGE_BASE 0x7C6C0000
    ENTRY _DllMain@12
    SOURCES wsock32.c network.c sockets.c transfer.c options.c select.c address.c names.c hosts.c
            answer.c tables.c services.c messages.c requests.c protocols.c errors.c stubs.c
            memory.c ../netcall/netcall.c ../netcall/settings.c
    IMPORTS kernel32.def advapi32.def
    INCLUDES "${CMAKE_SOURCE_DIR}/components/include"
    HEADERS ${network_call_headers} "${CMAKE_CURRENT_SOURCE_DIR}/netcall/settings.h"
    OUT_VARIABLE wsock32_library)
set(FOREVER95_WSOCK32_LIBRARY "${wsock32_library}" PARENT_SCOPE)

# ICMP.DLL, ours: echo requests, which PING is made of (ADR-710), over the same
# call.
forever95_build_program(
    NAME ICMP.DLL
    DIRECTORY icmp
    LIBRARY
    EXPORTS icmp.def
    IMAGE_BASE 0x7E520000
    ENTRY _DllMain@12
    SOURCES icmp.c ../netcall/netcall.c ../wsock32/memory.c
    IMPORTS kernel32.def
    INCLUDES "${CMAKE_SOURCE_DIR}/components/include"
    HEADERS ${network_call_headers}
    OUT_VARIABLE icmp_library)
set(FOREVER95_ICMP_LIBRARY "${icmp_library}" PARENT_SCOPE)

# FETCH.EXE and ANSWER.EXE, two console programs for trying a network, as
# tools/net-try.sh does: a page of a web server, and a port that answers.
foreach(NETWORK_PROGRAM IN ITEMS FETCH ANSWER)
    string(TOLOWER "${NETWORK_PROGRAM}" network_directory)
    forever95_build_program(
        NAME ${NETWORK_PROGRAM}.EXE
        DIRECTORY ${network_directory}
        CONSOLE
        SOURCES ${network_directory}.c ../nettext/nettext.c
        IMPORTS kernel32.def wsock32.def
        HEADERS "${CMAKE_CURRENT_SOURCE_DIR}/nettext/nettext.h"
        OUT_VARIABLE network_program)
    set(FOREVER95_${NETWORK_PROGRAM}_PROGRAM "${network_program}" PARENT_SCOPE)
endforeach()

# The letters of the video ROM a DOS program finds (ADR-366), made from what the
# console window's are.
set(glyph_spleen "${CMAKE_SOURCE_DIR}/third_party/spleen")
set(glyph_drawn "${CMAKE_CURRENT_SOURCE_DIR}/console")
set(glyph_arguments
    --record "${glyph_spleen}/SOURCE.txt"
    --spleen "${glyph_spleen}/spleen-5x8.bdf"
    --spleen "${glyph_spleen}/spleen-6x12.bdf"
    --spleen "${glyph_spleen}/spleen-8x16.bdf"
    --drawn 4x6 "${glyph_drawn}/glyphs-4x6.txt"
    --drawn 5x8 "${glyph_drawn}/glyphs-5x8.txt"
    --drawn 6x12 "${glyph_drawn}/glyphs.txt"
    --drawn 8x16 "${glyph_drawn}/glyphs-8x16.txt")
set(glyph_inputs
    "${CMAKE_SOURCE_DIR}/tools/console_font.py"
    "${CMAKE_SOURCE_DIR}/tools/font_table.py"
    "${glyph_spleen}/SOURCE.txt"
    "${glyph_spleen}/spleen-5x8.bdf"
    "${glyph_spleen}/spleen-6x12.bdf"
    "${glyph_spleen}/spleen-8x16.bdf"
    "${glyph_drawn}/glyphs-4x6.txt"
    "${glyph_drawn}/glyphs-5x8.txt"
    "${glyph_drawn}/glyphs.txt"
    "${glyph_drawn}/glyphs-8x16.txt")
set(bios_glyphs "${CMAKE_CURRENT_BINARY_DIR}/vmhost/bios_glyphs.h")
add_custom_command(
    OUTPUT "${bios_glyphs}"
    COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/console_font.py"
            ${glyph_arguments} --bios "${bios_glyphs}"
    DEPENDS ${glyph_inputs}
    COMMENT "Making the letters of a DOS program's video ROM"
    VERBATIM)

# PING.EXE, a console program: whether another computer answers.
forever95_build_program(
    NAME PING.EXE
    DIRECTORY ping
    CONSOLE
    SOURCES ping.c ../nettext/nettext.c
    IMPORTS kernel32.def wsock32.def icmp.def
    HEADERS "${CMAKE_CURRENT_SOURCE_DIR}/nettext/nettext.h"
    OUT_VARIABLE ping_program)
set(FOREVER95_PING_PROGRAM "${ping_program}" PARENT_SCOPE)

# DOSHOST.EXE, the host a DOS program runs in (ADR-269, ADR-273): a console
# program, so every tree builds it. Its pure layers are the host tests' too.
# The template of its one box is made by Setup's writer of them (ADR-357).
forever95_build_program(
    NAME DOSHOST.EXE
    DIRECTORY vmhost
    CONSOLE
    SOURCES doshost.c dos_os.c v86.c cpu.c command.c load.c services.c dos_files.c dos_dirs.c dos_names.c
            dos_searches.c dos_memory.c dos_process.c pc.c machine.c bios.c video.c vga.c vga_memory.c
            video_modes.c video_colours.c video_window.c video_glyphs.c bios_fonts.c vesa.c
            screen.c keyboard.c chario.c
            multiplex.c longnames.c long_os.c mouse.c mouse_pointer.c xms.c appsinf.c pif.c
            settings.c packet.c packet_card.c ../netcall/netcall.c
            picture.c viewer.c
            bios_clock.c cmos.c adlib.c dma.c soundblaster.c sound_ring.c sound_out.c
            segments.c protected.c decode16.c ldt.c dpmi.c dpmi_levels.c dpmi_interrupts.c
            dpmi_faults.c dpmi_real.c dpmi_segments.c dpmi_memory.c dpmi_calls.c dpmi_dos.c
            dpmi_exec.c dosfault.c dosfault_text.c
            ../setup/template.c ../wsock32/memory.c ../../kernel/arch/i386/ldt_check.c
    IMPORTS kernel32.def
    INCLUDES "${CMAKE_SOURCE_DIR}/components/include"
    HEADERS "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/cpu.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/command.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/dos.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/dos_memory.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/dos_process.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/pc.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/machine.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/bios.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/video.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/vga.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/video_modes.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/video_colours.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/video_glyphs.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/bios_fonts.h"
            "${bios_glyphs}"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/vesa.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/picture.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/viewer.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/include/dos_view.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/cmos.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/adlib.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/dma.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/soundblaster.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/sound_ring.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/sound_out.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/dos_os.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/v86.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/screen.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/keyboard.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/chario.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/multiplex.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/longnames.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/long_os.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/mouse.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/mouse_pointer.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/xms.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/packet.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/packet_card.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/appsinf.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/pif.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/settings.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/segments.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/protected.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/decode16.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/dpmi.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/dpmi_state.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/ldt.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/dosfault.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/template.h"
            "${CMAKE_SOURCE_DIR}/kernel/arch/i386/ldt_check.h"
            ${network_call_headers}
    OUT_VARIABLE doshost_program)
set(FOREVER95_DOSHOST_PROGRAM "${doshost_program}" PARENT_SCOPE)

if(NOT FOREVER95_GUI)
    return()
endif()

# WINMM.DLL, ours, in ring 3 (ADR-387). It plays through the kernel's wave
# device (ADR-386). Its window callbacks take USER32, so GUI trees only;
# carried as a file on C: and as a boot module, never in the kernel's image.
# The FM instruments of its MIDI side are one table, made of Freedoom's files
# (ADR-730).
set(fm_bank "${CMAKE_CURRENT_BINARY_DIR}/winmm/fm_bank.h")
set(fm_instruments "${CMAKE_SOURCE_DIR}/third_party/freedoom-genmidi")
file(GLOB fm_instrument_files CONFIGURE_DEPENDS "${fm_instruments}/instruments/*.sbi")
add_custom_command(
    OUTPUT "${fm_bank}"
    COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/fm_bank.py"
            "${fm_instruments}/SOURCE.txt" "${fm_bank}"
    DEPENDS "${CMAKE_SOURCE_DIR}/tools/fm_bank.py" "${CMAKE_SOURCE_DIR}/tools/third_party.py"
            "${fm_instruments}/SOURCE.txt" "${fm_instruments}/config.py" ${fm_instrument_files}
    COMMENT "Making WINMM.DLL's FM instruments"
    VERBATIM)
forever95_build_program(
    NAME WINMM.DLL
    DIRECTORY winmm
    LIBRARY
    EXPORTS winmm.def
    IMAGE_BASE 0x7FF00000
    ENTRY _DllMain@12
    SOURCES winmm.c waveout.c midiout.c playsound.c time.c mmio.c mci.c mci_errors.c sequencer.c
            midi_song.c fm_output.c fm_synth.c stubs.c
    IMPORTS kernel32.def user32.def advapi32.def
    HEADERS "${CMAKE_CURRENT_SOURCE_DIR}/winmm/winmm.h" "${fm_bank}"
    OUT_VARIABLE winmm_library)
set(FOREVER95_WINMM_LIBRARY "${winmm_library}" PARENT_SCOPE)

# MMTASK.EXE, the system sounds' helper (ADR-390): it plays through WINMM what
# MessageBeep, Beep and message boxes ask the kernel for. GUI trees only, as
# WINMM is.
forever95_build_program(
    NAME MMTASK.EXE
    DIRECTORY mmtask
    SOURCES mmtask.c
    IMPORTS kernel32.def winmm.def
    OUT_VARIABLE mmtask_program)
set(FOREVER95_MMTASK_PROGRAM "${mmtask_program}" PARENT_SCOPE)

# DDRAW.DLL, ours, in ring 3 (ADR-480): DirectX 3's DirectDraw, which
# Windows 95's reference has, at a base of our own, since DirectX 3's lies in
# the shared arena. It draws for windowed programs, so GUI trees only;
# carried as a file on C: and as a boot module, never in the kernel's image.
forever95_build_program(
    NAME DDRAW.DLL
    DIRECTORY ddraw
    LIBRARY
    EXPORTS ddraw.def
    IMAGE_BASE 0x7FD40000
    ENTRY _DllMain@12
    SOURCES ddraw.c object.c direct3d.c surface.c palette.c clipper.c surface_dc.c stubs.c display.c
            ddraw_blit.c ddraw_caps.c ddraw_chain.c ddraw_refresh.c ddraw_format.c ddraw_layout.c
            ddraw_level.c ddraw_modes.c ddraw_palette.c ddraw_clip.c ddraw_rows.c
    IMPORTS kernel32.def user32.def gdi32.def
    OUT_VARIABLE ddraw_library)
set(FOREVER95_DDRAW_LIBRARY "${ddraw_library}" PARENT_SCOPE)

# DSOUND.DLL, ours, in ring 3 (ADR-484, ADR-494): DirectX 3's DirectSound,
# which Windows 95's reference has, at a base of our own beside DDRAW.DLL's, as
# DirectX 3's lies in the shared arena too. It asks WINMM for the wave devices,
# and plays its buffers through the kernel's records and the audio server's
# mixer, so GUI trees only; carried as a file on C: and as a boot module, never
# in the kernel's image.
forever95_build_program(
    NAME DSOUND.DLL
    DIRECTORY dsound
    LIBRARY
    EXPORTS dsound.def
    IMAGE_BASE 0x7FD80000
    ENTRY _DllMain@12
    SOURCES dsound.c device.c buffer.c buffer3d.c dsound_rules.c
    IMPORTS kernel32.def winmm.def
    OUT_VARIABLE dsound_library)
set(FOREVER95_DSOUND_LIBRARY "${dsound_library}" PARENT_SCOPE)

# W16HOST.EXE, the host a 16-bit Windows program runs in (ADR-269, ADR-276,
# ADR-278): a windowed program, so GUI trees only, built from the VM host's
# sources and its own. The kernel's LDT rule and the V86 monitor's decoder
# are linked in, as COMDLG32 links the shell's link reader. Every header of
# both directories is an input, so a changed declaration rebuilds it.
file(GLOB w16host_headers CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/w16host/include/*.h"
     "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/*.h" "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/*.h")
forever95_build_program(
    NAME W16HOST.EXE
    DIRECTORY w16host
    SOURCES w16host.c entry.c registries.c kernel16.c user16.c task.c load16.c ne.c global.c
            local.c system16.c heap16.c file16.c string16.c module16.c sysmod16.c exec16.c catch16.c sel16.c keyboard16.c input16.c intl16.c temp16.c clip16.c meta16.c hook16.c mdi16.c map16.c print16.c res16.c format16.c instance16.c handles16.c widen16.c proc16.c msg16.c class16.c window16.c message16.c geometry16.c gdi16.c region16.c draw16.c paint16.c dib16.c iconres.c icon16.c iconmem16.c template16.c edit16.c menu16.c dialog16.c more16.c absent16.c shell16.c launch16.c sound16.c mm16.c mci16.c mmio16.c late16.c tick16.c ver16.c winsock16.c float16.c comm16.c tool16.c walk16.c told16.c ddeml16.c lz.c lz16.c reg16.c fault16.c syserr16.c thunk16.c w16_modules.c ../comdlg32/file_title.c ../wsock32/memory.c ../vmhost/cpu.c ../vmhost/segments.c ../vmhost/ldt.c ../vmhost/pm16.c
            ../vmhost/faultbox.c ../vmhost/faultbox_text.c
            ../vmhost/services.c ../vmhost/bios_clock.c ../vmhost/dos_files.c ../vmhost/dos_dirs.c
            ../vmhost/dos_names.c
            ../vmhost/longnames.c ../vmhost/long_os.c
            ../vmhost/dos_searches.c
            ../vmhost/dos_os.c ../vmhost/command.c
            ../../kernel/arch/i386/ldt_check.c ../vmhost/decode16.c
    IMPORTS kernel32.def user32.def gdi32.def shell32.def advapi32.def
    HEADERS ${w16host_headers}
            "${CMAKE_SOURCE_DIR}/kernel/arch/i386/ldt_check.h"
            "${FOREVER95_W16_MODULE_DATA}"
    OUT_VARIABLE w16host_program)
add_dependencies(program_W16HOST_EXE w16_module_data)
set(FOREVER95_W16HOST_PROGRAM "${w16host_program}" PARENT_SCOPE)

# COMDLG32.DLL, ours, in ring 3 at Windows 95's base and with its ordinals
# (ADR-209). Every GUI boot carries it as the catalog's built-in library, a
# module that counts as none (ADR-252), as the system DLL it replaces was in
# every boot. Its old-style
# Open box draws the shell's folder and drive, and an open folder of its
# own; its template is laid out as Windows 95's measured (86R): the
# controls' numbers are styles, each in Windows 95's measured form once the
# dialog manager has turned a border into a client edge.
set(comdlg32_made "${CMAKE_CURRENT_BINARY_DIR}/comdlg32")
set(comdlg32_icons)
foreach(picture IN ITEMS "comdlg32:folder_open" "shell:folder" "shell:drive" "shell:computer")
    string(REPLACE ":" ";" parts "${picture}")
    list(GET parts 0 art_dir)
    list(GET parts 1 art_name)
    set(icon "${comdlg32_made}/${art_name}.ico")
    set(art "${CMAKE_CURRENT_SOURCE_DIR}/${art_dir}/art")
    add_custom_command(
        OUTPUT "${icon}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${comdlg32_made}"
        COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/program_art.py" ico
                "${art}/${art_name}.txt" "${art}/${art_name}16.txt" "${icon}"
        DEPENDS "${CMAKE_SOURCE_DIR}/tools/program_art.py" "${CMAKE_SOURCE_DIR}/tools/icon_gen.py"
                "${art}/${art_name}.txt" "${art}/${art_name}16.txt"
        COMMENT "Drawing COMDLG32's ${art_name} picture"
        VERBATIM)
    list(APPEND comdlg32_icons "${icon}")
endforeach()
# The Open box's toolbar pictures: COMCTL32's view strip, ours drawn as the
# folder windows' are (their strip's last twelve), or, in a local build with
# Windows 95's assets, COMCTL32's own (win95-assets.sh).
if(FOREVER95_WIN95_ASSETS AND EXISTS "${FOREVER95_WIN95_ASSETS}/comdlg32/toolbar.bmp")
    set(comdlg32_view_strip "${FOREVER95_WIN95_ASSETS}/comdlg32/toolbar.bmp")
else()
    set(comdlg32_view_strip "${comdlg32_made}/view.bmp")
    add_custom_command(
        OUTPUT "${comdlg32_view_strip}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${comdlg32_made}"
        COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/program_art.py" bmp
                "${CMAKE_CURRENT_SOURCE_DIR}/shell/art/toolbar.txt" "${comdlg32_view_strip}" 15 12
        DEPENDS "${CMAKE_SOURCE_DIR}/tools/program_art.py" "${CMAKE_SOURCE_DIR}/tools/icon_gen.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/shell/art/toolbar.txt"
        COMMENT "Drawing the Open box's toolbar"
        VERBATIM)
endif()
list(APPEND comdlg32_icons "${comdlg32_view_strip}")
set(comdlg32_resources "${comdlg32_made}/comdlg32.rc")
string(CONCAT comdlg32_rc_lines
    "1 ICON \"${comdlg32_made}/folder_open.ico\"\n"
    "2 ICON \"${comdlg32_made}/folder.ico\"\n"
    "3 ICON \"${comdlg32_made}/drive.ico\"\n"
    "4 ICON \"${comdlg32_made}/computer.ico\"\n"
    "1 BITMAP \"${comdlg32_view_strip}\"\n"
    "1536 DIALOG 36, 24, 268, 134\n"
    "STYLE 0x80C86084\n"
    "CAPTION \"Open\"\n"
    "FONT 8, \"MS Sans Serif\"\n"
    "BEGIN\n"
    "    CONTROL \"File &name:\", 1090, \"Static\", 0x50020000, 6, 6, 76, 9\n"
    "    CONTROL \"\", 1152, \"Edit\", 0x50810480, 6, 16, 90, 12\n"
    "    CONTROL \"\", 1120, \"ListBox\", 0x50A11053, 6, 32, 90, 68\n"
    "    CONTROL \"&Folders:\", -1, \"Static\", 0x50020000, 110, 6, 96, 9\n"
    "    CONTROL \"\", 1088, \"Static\", 0x50020080, 110, 18, 96, 9\n"
    "    CONTROL \"\", 1121, \"ListBox\", 0x50A11053, 110, 32, 96, 68\n"
    "    CONTROL \"List files of &type:\", 1089, \"Static\", 0x50020000, 6, 104, 90, 9\n"
    "    CONTROL \"\", 1136, \"ComboBox\", 0x50A10043, 6, 114, 90, 36\n"
    "    CONTROL \"Dri&ves:\", 1091, \"Static\", 0x50020000, 110, 104, 96, 9\n"
    "    CONTROL \"\", 1137, \"ComboBox\", 0x50A10353, 110, 114, 96, 68\n"
    "    CONTROL \"OK\", 1, \"Button\", 0x50030001, 212, 6, 50, 14\n"
    "    CONTROL \"Cancel\", 2, \"Button\", 0x50030000, 212, 24, 50, 14\n"
    "    CONTROL \"&Help\", 1038, \"Button\", 0x50030000, 212, 43, 50, 14\n"
    "    CONTROL \"&Read only\", 1040, \"Button\", 0x50030003, 212, 63, 50, 12\n"
    "END\n"
    # The Find and Replace boxes, laid out as Windows 95's (86F; Q24FIND).
    "1540 DIALOG 30, 73, 236, 62\n"
    "STYLE 0x80C820C4\n"
    "CAPTION \"Find\"\n"
    "FONT 8, \"MS Sans Serif\"\n"
    "BEGIN\n"
    "    CONTROL \"Fi&nd what:\", -1, \"Static\", 0x50000000, 4, 8, 42, 8\n"
    "    CONTROL \"\", 1152, \"Edit\", 0x50830080, 47, 7, 128, 12\n"
    "    CONTROL \"Match &whole word only\", 1040, \"Button\", 0x50030003, 4, 26, 100, 12\n"
    "    CONTROL \"Match &case\", 1041, \"Button\", 0x50010003, 4, 42, 64, 12\n"
    "    CONTROL \"Direction\", 1072, \"Button\", 0x50000007, 107, 26, 68, 28\n"
    "    CONTROL \"&Up\", 1056, \"Button\", 0x50030009, 111, 38, 25, 12\n"
    "    CONTROL \"&Down\", 1057, \"Button\", 0x50010009, 138, 38, 35, 12\n"
    "    CONTROL \"&Find Next\", 1, \"Button\", 0x50030001, 182, 5, 50, 14\n"
    "    CONTROL \"Cancel\", 2, \"Button\", 0x50030000, 182, 23, 50, 14\n"
    "    CONTROL \"&Help\", 1038, \"Button\", 0x50030000, 182, 45, 50, 14\n"
    "END\n"
    "1541 DIALOG 36, 44, 230, 94\n"
    "STYLE 0x80C820C4\n"
    "CAPTION \"Replace\"\n"
    "FONT 8, \"MS Sans Serif\"\n"
    "BEGIN\n"
    "    CONTROL \"Fi&nd what:\", -1, \"Static\", 0x50000000, 4, 9, 48, 8\n"
    "    CONTROL \"\", 1152, \"Edit\", 0x50830080, 54, 7, 114, 12\n"
    "    CONTROL \"Re&place with:\", -1, \"Static\", 0x50000000, 4, 26, 48, 8\n"
    "    CONTROL \"\", 1153, \"Edit\", 0x50830080, 54, 24, 114, 12\n"
    "    CONTROL \"Match &whole word only\", 1040, \"Button\", 0x50030003, 5, 46, 104, 12\n"
    "    CONTROL \"Match &case\", 1041, \"Button\", 0x50010003, 5, 62, 59, 12\n"
    "    CONTROL \"&Find Next\", 1, \"Button\", 0x50030001, 174, 4, 50, 14\n"
    "    CONTROL \"&Replace\", 1024, \"Button\", 0x50030000, 174, 21, 50, 14\n"
    "    CONTROL \"Replace &All\", 1025, \"Button\", 0x50030000, 174, 38, 50, 14\n"
    "    CONTROL \"Cancel\", 2, \"Button\", 0x50030000, 174, 55, 50, 14\n"
    "    CONTROL \"&Help\", 1038, \"Button\", 0x50030000, 174, 75, 50, 14\n"
    "END\n"
    # ChooseColorA's box, laid out as Windows 95's (86R:146-312).
    "CHOOSECOLOR DIALOG 2, 0, 298, 184\n"
    "STYLE 0x80C860C4\n"
    "CAPTION \"Color\"\n"
    "FONT 8, \"MS Sans Serif\"\n"
    "BEGIN\n"
    "    CONTROL \"&Basic colors:\", -1, \"Static\", 0x50020000, 4, 4, 140, 9\n"
    "    CONTROL \"\", 720, \"Static\", 0x5003000B, 4, 14, 140, 86\n"
    "    CONTROL \"&Custom colors:\", -1, \"Static\", 0x50020000, 4, 106, 140, 9\n"
    "    CONTROL \"\", 721, \"Static\", 0x5003000B, 4, 116, 140, 28\n"
    "    CONTROL \"&Define Custom Colors >>\", 719, \"Button\", 0x50030000, 4, 150, 140, 14\n"
    "    CONTROL \"OK\", 1, \"Button\", 0x50030001, 4, 166, 44, 14\n"
    "    CONTROL \"Cancel\", 2, \"Button\", 0x50030000, 52, 166, 44, 14\n"
    "    CONTROL \"&Help\", 1038, \"Button\", 0x50030000, 100, 166, 44, 14\n"
    "    CONTROL \"\", 710, \"Static\", 0x5000100B, 152, 4, 118, 116\n"
    "    CONTROL \"\", 702, \"Static\", 0x5000100B, 280, 4, 8, 116\n"
    "    CONTROL \"\", 709, \"Static\", 0x5000100B, 152, 124, 40, 26\n"
    "    CONTROL \"&o\", 713, \"Button\", 0x50030000, 300, 200, 4, 14\n"
    "    CONTROL \"Color\", 730, \"Static\", 0x50020002, 152, 151, 20, 9\n"
    "    CONTROL \"|S&olid\", 731, \"Static\", 0x50020000, 172, 151, 20, 9\n"
    "    CONTROL \"Hu&e:\", 723, \"Static\", 0x50020002, 194, 126, 20, 9\n"
    "    CONTROL \"\", 703, \"Edit\", 0x50830000, 216, 124, 18, 12\n"
    "    CONTROL \"&Sat:\", 724, \"Static\", 0x50020002, 194, 140, 20, 9\n"
    "    CONTROL \"\", 704, \"Edit\", 0x50830000, 216, 138, 18, 12\n"
    "    CONTROL \"&Lum:\", 725, \"Static\", 0x50020002, 194, 154, 20, 9\n"
    "    CONTROL \"\", 705, \"Edit\", 0x50830000, 216, 152, 18, 12\n"
    "    CONTROL \"&Red:\", 726, \"Static\", 0x50020002, 243, 126, 24, 9\n"
    "    CONTROL \"\", 706, \"Edit\", 0x50830000, 269, 124, 18, 12\n"
    "    CONTROL \"&Green:\", 727, \"Static\", 0x50020002, 243, 140, 24, 9\n"
    "    CONTROL \"\", 707, \"Edit\", 0x50830000, 269, 138, 18, 12\n"
    "    CONTROL \"Bl&ue:\", 728, \"Static\", 0x50020002, 243, 154, 24, 9\n"
    "    CONTROL \"\", 708, \"Edit\", 0x50830000, 269, 152, 18, 12\n"
    "    CONTROL \"&Add to Custom Colors\", 712, \"Button\", 0x50030000, 152, 166, 142, 14\n"
    "END\n"
    # ChooseFontA's box, laid out as Windows 95's (86R:373-463).
    "1543 DIALOG 13, 54, 263, 196\n"
    "STYLE 0x80C860C4\n"
    "CAPTION \"Font\"\n"
    "FONT 8, \"MS Sans Serif\"\n"
    "BEGIN\n"
    "    CONTROL \"&Font:\", 1088, \"Static\", 0x50020000, 7, 7, 40, 9\n"
    "    CONTROL \"\", 1136, \"ComboBox\", 0x50210B51, 7, 16, 98, 76\n"
    "    CONTROL \"Font st&yle:\", 1089, \"Static\", 0x50020000, 110, 7, 44, 9\n"
    "    CONTROL \"\", 1137, \"ComboBox\", 0x50210801, 110, 16, 62, 76\n"
    "    CONTROL \"&Size:\", 1090, \"Static\", 0x50020000, 177, 7, 30, 9\n"
    "    CONTROL \"\", 1138, \"ComboBox\", 0x50210B11, 177, 16, 27, 76\n"
    "    CONTROL \"OK\", 1, \"Button\", 0x50030001, 210, 16, 45, 14\n"
    "    CONTROL \"Cancel\", 2, \"Button\", 0x50030000, 210, 32, 45, 14\n"
    "    CONTROL \"&Apply\", 1026, \"Button\", 0x50030000, 210, 48, 45, 14\n"
    "    CONTROL \"&Help\", 1038, \"Button\", 0x50030000, 210, 64, 45, 14\n"
    "    CONTROL \"Effects\", 1072, \"Button\", 0x50020007, 7, 97, 98, 72\n"
    "    CONTROL \"Stri&keout\", 1040, \"Button\", 0x50010003, 13, 110, 49, 10\n"
    "    CONTROL \"&Underline\", 1041, \"Button\", 0x50000003, 13, 123, 51, 10\n"
    "    CONTROL \"&Color:\", 1091, \"Static\", 0x50020000, 13, 136, 30, 9\n"
    "    CONTROL \"\", 1139, \"ComboBox\", 0x50A10253, 13, 146, 82, 100\n"
    "    CONTROL \"Sample\", 1073, \"Button\", 0x50020007, 110, 97, 94, 43\n"
    "    CONTROL \"AaBbYyZz\", 1092, \"Static\", 0x40020081 | NOT 0x10000000, 118, 111, 77, 23\n"
    "    CONTROL \"\", 1093, \"Static\", 0x50000080, 7, 176, 196, 20\n"
    "    CONTROL \"Sc&ript:\", 1094, \"Static\", 0x50020000, 110, 147, 30, 9\n"
    "    CONTROL \"\", 1140, \"ComboBox\", 0x50A10253, 110, 157, 94, 30\n"
    "END\n"
    # The Explorer-style Open and Save As box, laid out as Windows 95's (86:34-95).
    "1547 DIALOG 0, 0, 280, 164\n"
    "STYLE 0x92C820C4\n"
    "CAPTION \"Open\"\n"
    "FONT 8, \"MS Sans Serif\"\n"
    "BEGIN\n"
    "    CONTROL \"Look &in:\", 1091, \"Static\", 0x50020100, 7, 6, 41, 8\n"
    "    CONTROL \"\", 1137, \"ComboBox\", 0x50210213, 50, 3, 138, 100\n"
    "    CONTROL \"\", 1088, \"Static\", 0x40000000 | NOT 0x10000000, 188, 2, 82, 17\n"
    "    CONTROL \"\", 1120, \"ListBox\", 0x40900303 | NOT 0x10000000, 4, 20, 272, 85\n"
    "    CONTROL \"\", 1121, \"SHELLDLL_DefView\", 0x56010000, 4, 20, 272, 85\n"
    "    CONTROL \"File &name:\", 1090, \"Static\", 0x50020100, 5, 112, 36, 8\n"
    "    CONTROL \"\", 1152, \"Edit\", 0x50810080, 54, 110, 155, 12\n"
    "    CONTROL \"Files of &type:\", 1089, \"Static\", 0x50020100, 5, 128, 46, 8\n"
    "    CONTROL \"\", 1136, \"ComboBox\", 0x50210003, 54, 126, 155, 100\n"
    "    CONTROL \"Open as &read-only\", 1040, \"Button\", 0x50010003, 54, 145, 74, 10\n"
    "    CONTROL \"&Open\", 1, \"Button\", 0x50010001, 222, 110, 50, 14\n"
    "    CONTROL \"Cancel\", 2, \"Button\", 0x50010000, 222, 128, 50, 14\n"
    "    CONTROL \"&Help\", 1038, \"Button\", 0x50010000, 222, 145, 50, 14\n"
    "END\n")

# COMDLG32's sentences (strings.txt): its own words, or, in a local build
# with Windows 95's assets, its COMDLG32.DLL's (tools/shell_helps.py).
set(comdlg32_strings "${CMAKE_CURRENT_SOURCE_DIR}/comdlg32/strings.txt")
set(comdlg32_strings_rc "${comdlg32_made}/strings.rc")
set(comdlg32_strings_from)
if(FOREVER95_WIN95_COMDLG32)
    set(comdlg32_strings_from "COMDLG32=${FOREVER95_WIN95_ASSETS}/comdlg32/COMDLG32.DLL")
endif()
file(MAKE_DIRECTORY "${comdlg32_made}")
execute_process(
    COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_SOURCE_DIR}/tools/shell_helps.py" rc
            "${comdlg32_strings}" "${comdlg32_strings_rc}" ${comdlg32_strings_from}
    RESULT_VARIABLE comdlg32_strings_result)
if(NOT comdlg32_strings_result EQUAL 0)
    message(FATAL_ERROR "COMDLG32's sentences could not be made")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${comdlg32_strings}"
             "${CMAKE_SOURCE_DIR}/tools/shell_helps.py"
             "${CMAKE_SOURCE_DIR}/tools/shell32_about.py")
if(comdlg32_strings_from)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
                 "${FOREVER95_WIN95_ASSETS}/comdlg32/COMDLG32.DLL")
endif()
file(READ "${comdlg32_strings_rc}" comdlg32_strings_lines)
forever95_write_if_changed("${comdlg32_resources}" "${comdlg32_rc_lines}"
    "${comdlg32_strings_lines}")

forever95_build_program(
    NAME COMDLG32.DLL
    DIRECTORY comdlg32
    LIBRARY
    EXPORTS comdlg32.def
    IMAGE_BASE 0x7FE90000
    ENTRY _DllMain@12
    SOURCES comdlg32.c open_box.c print.c find.c file_title.c explorer.c color.c font.c ../views/views.c
            ../views/listview.c ../views/header.c ../views/tabs.c ../views/tips.c
            ../views/status.c ../views/toolbar.c ../views/icon_layout.c
            ../../kernel/win32/shell32/link_read.c ../shell/folder_text.c ../shell/type_icon.c
    IMPORTS kernel32.def user32.def gdi32.def shell32.def advapi32.def
    HEADERS "${CMAKE_CURRENT_SOURCE_DIR}/comdlg32/file_title.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/shell/folder_text.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/shell/type_icon.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/views/views.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/views/icon_layout.h"
            "${CMAKE_SOURCE_DIR}/kernel/win32/shell32/link_read.h"
    RESOURCES "${comdlg32_resources}"
    RESOURCE_INPUTS ${comdlg32_icons}
    OUT_VARIABLE comdlg32_library)
set(FOREVER95_COMDLG32_LIBRARY "${comdlg32_library}" PARENT_SCOPE)

# COMCTL32.DLL, ours, in ring 3 (ADR-407): the property sheet, its tabs, the
# trackbar and the up-down our Display Properties needs, at Windows 95's
# ordinals; the rest are stubs that say so (ADR-251). Carried as a file on C:
# and as a boot module, never in the kernel's image; images with Windows 95's
# own COMCTL32 carry that one instead.
forever95_build_program(
    NAME COMCTL32.DLL
    DIRECTORY comctl32
    LIBRARY
    EXPORTS comctl32.def
    IMAGE_BASE 0x7FE00000
    ENTRY _DllMain@12
    SOURCES comctl32.c tab.c trackbar.c updown.c sheet.c stubs.c
    IMPORTS kernel32.def user32.def gdi32.def
    HEADERS "${CMAKE_CURRENT_SOURCE_DIR}/comctl32/comctl32.h"
    OUT_VARIABLE comctl32_library)
set(FOREVER95_COMCTL32_LIBRARY "${comctl32_library}" PARENT_SCOPE)

# DESK.CPL, ours (ADR-408): the Control Panel's Display applet, Display
# Properties laid out as Windows 95's, over our COMCTL32 or Windows 95's; and
# CONTROL.EXE, which opens an applet as Windows 95's "CONTROL.EXE DESK.CPL"
# does. Carried as files on C: and as boot modules. Its pictures and words: a
# monitor of my own as its icon, drawn as character art, and its own sentences
# (desk/strings.txt); or, in a local build with Windows 95's assets, Windows
# 95's DESK.CPL's icon, name and comment, and its DESKCP16.DLL's sentences and
# monitor (win95-assets.sh, tools/shell_helps.py).
set(desk_made "${CMAKE_CURRENT_BINARY_DIR}/desk")
set(desk_art "${CMAKE_CURRENT_SOURCE_DIR}/desk/art")
set(desk_win95 "${FOREVER95_WIN95_ASSETS}/desk")
set(desk_strings "${CMAKE_CURRENT_SOURCE_DIR}/desk/strings.txt")
set(desk_strings_rc "${desk_made}/strings.rc")
set(desk_strings_from)
set(desk_pictures "")
set(desk_picture_files)
if(FOREVER95_WIN95_ASSETS AND EXISTS "${desk_win95}/MANIFEST")
    message(STATUS "Display Properties in Windows 95's pictures and words, from ${desk_win95}")
    set(desk_icon "${desk_win95}/display.ico")
    set(desk_strings_from "DESK=${desk_win95}/DESK.CPL" "DESKCP16=${desk_win95}/DESKCP16.DLL")
    set(desk_pictures "1250 BITMAP \"${desk_win95}/monitor.bmp\"\n")
    set(desk_picture_files "${desk_win95}/monitor.bmp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${desk_win95}/DESK.CPL"
                 "${desk_win95}/DESKCP16.DLL")
else()
    set(desk_icon "${desk_made}/display.ico")
    add_custom_command(
        OUTPUT "${desk_icon}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${desk_made}"
        COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/program_art.py" ico
                "${desk_art}/display.txt" "${desk_art}/display16.txt" "${desk_icon}"
        DEPENDS "${CMAKE_SOURCE_DIR}/tools/program_art.py" "${CMAKE_SOURCE_DIR}/tools/icon_gen.py"
                "${desk_art}/display.txt" "${desk_art}/display16.txt"
        COMMENT "Drawing the Display applet's icon"
        VERBATIM)
endif()
file(MAKE_DIRECTORY "${desk_made}")
execute_process(
    COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_SOURCE_DIR}/tools/shell_helps.py" rc
            "${desk_strings}" "${desk_strings_rc}" ${desk_strings_from}
    RESULT_VARIABLE desk_strings_result)
if(NOT desk_strings_result EQUAL 0)
    message(FATAL_ERROR "DESK.CPL's sentences could not be made")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${desk_strings}"
             "${CMAKE_CURRENT_SOURCE_DIR}/desk/desk.rc" "${CMAKE_SOURCE_DIR}/tools/shell_helps.py"
             "${CMAKE_SOURCE_DIR}/tools/ne_resources.py")
file(READ "${desk_strings_rc}" desk_strings_lines)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/desk/desk.rc" desk_rc_lines)
forever95_write_if_changed("${desk_made}/desk.rc" "1 ICON \"${desk_icon}\"\n" "${desk_pictures}"
    "\n" "${desk_rc_lines}" "\n" "${desk_strings_lines}")
forever95_build_program(
    NAME DESK.CPL
    DIRECTORY desk
    LIBRARY
    EXPORTS desk.def
    IMAGE_BASE 0x7FD00000
    ENTRY _DllMain@12
    SOURCES desk.c background.c settings.c grayed.c preview.c
    IMPORTS kernel32.def user32.def gdi32.def advapi32.def comctl32.def comdlg32.def
    HEADERS "${CMAKE_CURRENT_SOURCE_DIR}/desk/desk.h"
    RESOURCES "${desk_made}/desk.rc"
    RESOURCE_INPUTS "${desk_icon}" ${desk_picture_files}
    OUT_VARIABLE desk_applet)
set(FOREVER95_DESK_APPLET "${desk_applet}" PARENT_SCOPE)
forever95_build_program(
    NAME CONTROL.EXE
    DIRECTORY control
    SOURCES control.c
    IMPORTS kernel32.def user32.def
    OUT_VARIABLE control_program)
set(FOREVER95_CONTROL_PROGRAM "${control_program}" PARENT_SCOPE)

# WINIPCFG.EXE, ours (ADR-714): how the PC is on its network, laid out as
# Windows 95's, and its address given back or asked for again. Carried as a file
# on C:. Its icon is the network's of my own.
set(network_made "${CMAKE_CURRENT_BINARY_DIR}/network")
set(network_icon "${network_made}/network.ico")
set(network_art "${CMAKE_SOURCE_DIR}/kernel/gfx/icons")
file(MAKE_DIRECTORY "${network_made}")
add_custom_command(
    OUTPUT "${network_icon}"
    COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/program_art.py" ico
            "${network_art}/network.txt" "${network_art}/network16.txt" "${network_icon}"
    DEPENDS "${CMAKE_SOURCE_DIR}/tools/program_art.py" "${CMAKE_SOURCE_DIR}/tools/icon_gen.py"
            "${network_art}/network.txt" "${network_art}/network16.txt"
    COMMENT "Drawing the network programs' icon"
    VERBATIM)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             "${CMAKE_CURRENT_SOURCE_DIR}/winipcfg/winipcfg.rc")
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/winipcfg/winipcfg.rc" winipcfg_rc_lines)
forever95_write_if_changed("${network_made}/winipcfg.rc" "1 ICON \"${network_icon}\"\n\n"
    "${winipcfg_rc_lines}")
forever95_build_program(
    NAME WINIPCFG.EXE
    DIRECTORY winipcfg
    SOURCES winipcfg.c facts.c ../netcall/netcall.c ../netcall/settings.c ../wsock32/memory.c
    IMPORTS kernel32.def user32.def advapi32.def wsock32.def
    INCLUDES "${CMAKE_SOURCE_DIR}/components/include"
    HEADERS ${network_call_headers} "${CMAKE_CURRENT_SOURCE_DIR}/netcall/settings.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/winipcfg/winipcfg.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/winipcfg/winipcfg_ids.h"
    RESOURCES "${network_made}/winipcfg.rc"
    RESOURCE_INPUTS "${network_icon}"
    OUT_VARIABLE winipcfg_program)
set(FOREVER95_WINIPCFG_PROGRAM "${winipcfg_program}" PARENT_SCOPE)

# NETCPL.CPL, ours (ADR-714): the Control Panel's Network applet, TCP/IP's own
# pages, over our COMCTL32 or Windows 95's, where an address, gateways and name
# servers are typed in.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             "${CMAKE_CURRENT_SOURCE_DIR}/netcpl/netcpl.rc")
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/netcpl/netcpl.rc" netcpl_rc_lines)
forever95_write_if_changed("${network_made}/netcpl.rc" "1 ICON \"${network_icon}\"\n\n"
    "${netcpl_rc_lines}")
forever95_build_program(
    NAME NETCPL.CPL
    DIRECTORY netcpl
    LIBRARY
    EXPORTS netcpl.def
    IMAGE_BASE 0x7FD20000
    ENTRY _DllMain@12
    SOURCES netcpl.c pages.c address_field.c ../netcall/netcall.c ../netcall/settings.c
            ../wsock32/memory.c
    IMPORTS kernel32.def user32.def gdi32.def advapi32.def comctl32.def
    INCLUDES "${CMAKE_SOURCE_DIR}/components/include"
    HEADERS ${network_call_headers} "${CMAKE_CURRENT_SOURCE_DIR}/netcall/settings.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/netcpl/netcpl.h"
    RESOURCES "${network_made}/netcpl.rc"
    RESOURCE_INPUTS "${network_icon}"
    OUT_VARIABLE netcpl_applet)
set(FOREVER95_NETCPL_APPLET "${netcpl_applet}" PARENT_SCOPE)

# OLE32.DLL, ours, in ring 3 (ADR-251): COM and OLE 2 within one process, as
# much of them as Paint and MFC 3.0 reach, and the shell's link class
# installers make shortcuts with (ADR-289); the rest are stubs that say so.
forever95_build_program(
    NAME OLE32.DLL
    DIRECTORY ole32
    LIBRARY
    EXPORTS ole32.def
    IMAGE_BASE 0x7FDC0000
    ENTRY _DllMain@12
    SOURCES ole32.c guid.c registry.c classes.c memory.c storage.c compobj.c data.c
            clipboard.c monikers.c objects.c shell_link.c stubs.c
            ../../kernel/win32/shell32/link_read.c
    IMPORTS kernel32.def advapi32.def user32.def gdi32.def
    HEADERS "${CMAKE_SOURCE_DIR}/kernel/win32/shell32/link_read.h"
    OUT_VARIABLE ole32_library)
set(FOREVER95_OLE32_LIBRARY "${ole32_library}" PARENT_SCOPE)

# OLEAUT32.DLL, ours, in ring 3 (ADR-251): BSTRs, VARIANTs and error objects
# at Windows 95's ordinals, which MFC's ANSI layer imports by number; what
# only automation reaches says so.
forever95_build_program(
    NAME OLEAUT32.DLL
    DIRECTORY oleaut32
    LIBRARY
    EXPORTS oleaut32.def
    IMAGE_BASE 0x7FE50000
    ENTRY _DllMain@12
    SOURCES oleaut32.c stubs.c
    IMPORTS kernel32.def ole32.def
    OUT_VARIABLE oleaut32_library)
set(FOREVER95_OLEAUT32_LIBRARY "${oleaut32_library}" PARENT_SCOPE)

# OLEDLG.DLL, ours, in ring 3 (ADR-251): OLE's standard boxes at Windows 95's
# ordinals, none of them built; each says so and answers as if cancelled.
forever95_build_program(
    NAME OLEDLG.DLL
    DIRECTORY oledlg
    LIBRARY
    EXPORTS oledlg.def
    IMAGE_BASE 0x7FE70000
    ENTRY _DllMain@12
    SOURCES oledlg.c stubs.c
    OUT_VARIABLE oledlg_library)
set(FOREVER95_OLEDLG_LIBRARY "${oledlg_library}" PARENT_SCOPE)

# F95SETUP.EXE, the part of Setup that runs in Forever95 (ADR-455): its first
# start's shell, the Setup Wizard over the backdrop, and the Windows programs
# it takes. The Setup CD carries it into C:\WINDOWS (cmake/Setup.cmake).
# Its pictures are ICONs by name, FOREVER95_SETUP_PICTURES of cmake/Setup.cmake.
set(setup_made "${CMAKE_CURRENT_BINARY_DIR}/setup")
set(setup_icons "")
set(setup_rc_lines "")
foreach(picture IN LISTS FOREVER95_SETUP_PICTURES)
    string(REPLACE "=" ";" arts "${picture}")
    list(POP_FRONT arts name)
    set(kind ico16)
    list(LENGTH arts count)
    if(count GREATER 1)
        set(kind ico)
    endif()
    set(icon "${setup_made}/${name}.ico")
    add_custom_command(
        OUTPUT "${icon}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${setup_made}"
        COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/program_art.py" ${kind} ${arts}
                "${icon}"
        DEPENDS "${CMAKE_SOURCE_DIR}/tools/program_art.py" "${CMAKE_SOURCE_DIR}/tools/icon_gen.py"
                ${arts}
        COMMENT "Drawing Setup's picture ${name}"
        VERBATIM)
    list(APPEND setup_icons "${icon}")
    string(APPEND setup_rc_lines "${name} ICON \"${icon}\"\n")
endforeach()
# The license, for the wizard's page that shows it.
set(setup_license "${setup_made}/license.txt")
set(license_file "${CMAKE_SOURCE_DIR}/LICENSES/LGPL-2.1-or-later.txt")
add_custom_command(
    OUTPUT "${setup_license}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${setup_made}"
    COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/license_text.py" page
            "${license_file}" "${setup_license}"
    DEPENDS "${CMAKE_SOURCE_DIR}/tools/license_text.py" "${license_file}"
    COMMENT "Making the license of Setup's page"
    VERBATIM)
string(APPEND setup_rc_lines "LICENSE RCDATA \"${setup_license}\"\n")
# What a disk's SYSTEM.INI has: a section of it goes into the one that Setup leaves.
set(setup_system_ini "${CMAKE_CURRENT_SOURCE_DIR}/init/SYSTEM.INI")
string(APPEND setup_rc_lines "SYSTEMINI RCDATA \"${setup_system_ini}\"\n")
set(setup_resources "${setup_made}/setup.rc")
forever95_write_if_changed("${setup_resources}" "${setup_rc_lines}")
forever95_build_program(
    NAME F95SETUP.EXE
    DIRECTORY setup
    SOURCES f95setup.c background.c look.c wizard.c template.c parts_page.c freedos_parts.c
            windows_parts.c checklist.c progress.c install.c files.c cabinets.c links.c components.c
            cab.c cab_inflate.c cab_quantum.c cab_index.c media.c packages.c zip.c freedos.c disk.c
            target.c mbr.c fat_volume.c dos/setup_ini.c dos/setup_text.c dos/setup_paths.c
            ../dos16/libc.c
    RESOURCES "${setup_resources}"
    RESOURCE_INPUTS ${setup_icons} "${setup_license}" "${setup_system_ini}"
    IMPORTS kernel32.def user32.def gdi32.def ole32.def advapi32.def
    HEADERS "${CMAKE_CURRENT_SOURCE_DIR}/setup/f95setup.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/parts_page.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/freedos_parts.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/windows_parts.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/checklist.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/template.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/components.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/look.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/cab.h" "${CMAKE_CURRENT_SOURCE_DIR}/setup/cab_index.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/cab_inflate.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/cab_quantum.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/files.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/media.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/packages.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/zip.h" "${CMAKE_CURRENT_SOURCE_DIR}/setup/freedos.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/disk.h" "${CMAKE_CURRENT_SOURCE_DIR}/setup/target.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/mbr.h" "${CMAKE_CURRENT_SOURCE_DIR}/setup/fat_volume.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/dos/setup_about.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/dos/setup_ini.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/dos/setup_paths.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/setup/dos/setup_text.h"
    OUT_VARIABLE setup_program)
set(FOREVER95_SETUP_PROGRAM "${setup_program}" PARENT_SCOPE)
set(FOREVER95_SETUP_RESOURCES "${setup_resources}" PARENT_SCOPE)
set(FOREVER95_SETUP_RESOURCE_INPUTS ${setup_icons} "${setup_license}" PARENT_SCOPE)

# The console window draws its own glyphs, a table for each cell of its font
# list: Spleen's through code page 437, drawings of the bytes whose
# characters Spleen lacks, and the 4x6 cell's own letters.
set(console_glyphs "${CMAKE_CURRENT_BINARY_DIR}/console/console_glyphs.h")
add_custom_command(
    OUTPUT "${console_glyphs}"
    COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/console_font.py"
            ${glyph_arguments} --output "${console_glyphs}"
    DEPENDS ${glyph_inputs}
    COMMENT "Making the console window's glyphs"
    VERBATIM)

# Its icon and its toolbar's pictures: drawn as character art, or, in a
# local build with Windows 95's assets, WINOLDAP's own (win95-assets.sh).
set(console_made "${CMAKE_CURRENT_BINARY_DIR}/console")
set(console_art "${CMAKE_CURRENT_SOURCE_DIR}/console/art")
if(FOREVER95_WIN95_ASSETS AND EXISTS "${FOREVER95_WIN95_ASSETS}/console/MANIFEST")
    set(console_icon "${FOREVER95_WIN95_ASSETS}/console/console.ico")
    set(console_toolbar "${FOREVER95_WIN95_ASSETS}/console/toolbar.bmp")
    message(STATUS "drawing the console window in WINOLDAP's pictures")
else()
    set(console_icon "${console_made}/console.ico")
    set(console_toolbar "${console_made}/toolbar.bmp")
    add_custom_command(
        OUTPUT "${console_icon}" "${console_toolbar}"
        COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/program_art.py" ico
                "${console_art}/console.txt" "${console_art}/console16.txt" "${console_icon}"
        COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/program_art.py" bmp
                "${console_art}/toolbar.txt" "${console_toolbar}"
        DEPENDS "${CMAKE_SOURCE_DIR}/tools/program_art.py" "${CMAKE_SOURCE_DIR}/tools/icon_gen.py"
                "${console_art}/console.txt" "${console_art}/console16.txt"
                "${console_art}/toolbar.txt"
        COMMENT "Drawing the console window's pictures"
        VERBATIM)
endif()
set(console_resources "${console_made}/console.rc")
forever95_write_if_changed("${console_resources}"
    "1 ICON \"${console_icon}\"\n"
    "1 BITMAP \"${console_toolbar}\"\n")

forever95_build_program(
    NAME CONSOLE.EXE
    DIRECTORY console
    SOURCES console.c view.c render.c keys.c fonts.c boxes.c ../views/console_bar.c
            ../views/font_list.c ../views/held_keys.c
    IMPORTS kernel32.def user32.def gdi32.def
    HEADERS "${console_glyphs}" "${CMAKE_CURRENT_SOURCE_DIR}/views/console_bar.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/views/font_list.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/views/held_keys.h"
    RESOURCES "${console_resources}"
    RESOURCE_INPUTS "${console_icon}" "${console_toolbar}"
    OUT_VARIABLE program)
set(FOREVER95_CONSOLE_PROGRAM "${program}" PARENT_SCOPE)

# DOSVIEW.EXE, the pictures a DOS program draws (ADR-360): DOSHOST.EXE starts
# it from C: when its program first asks for a mode of pixels. Its icon and its
# toolbar are the console window's, which it stands for.
set(dosview_resources "${CMAKE_CURRENT_BINARY_DIR}/dosview/dosview.rc")
forever95_write_if_changed("${dosview_resources}"
    "1 ICON \"${console_icon}\"\n"
    "1 BITMAP \"${console_toolbar}\"\n")
forever95_build_program(
    NAME DOSVIEW.EXE
    DIRECTORY dosview
    SOURCES dosview.c frame.c picture.c records.c screen.c ../views/console_bar.c
            ../views/font_list.c ../views/held_keys.c
    IMPORTS kernel32.def user32.def gdi32.def
    HEADERS "${CMAKE_CURRENT_SOURCE_DIR}/dosview/dosview.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/include/dos_view.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/views/console_bar.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/views/font_list.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/views/held_keys.h"
    RESOURCES "${dosview_resources}"
    RESOURCE_INPUTS "${console_icon}" "${console_toolbar}"
    OUT_VARIABLE dosview_program)
set(FOREVER95_DOSVIEW_PROGRAM "${dosview_program}" PARENT_SCOPE)

# SHELL.EXE, the optional shell: a taskbar with a Start menu, a button for
# each program's window and a clock (ADR-186). Only the images that name it
# as their shell carry it. Its icon, which its Start button shows too, is the
# system's logo, drawn from the kernel's art.
set(shell_made "${CMAKE_CURRENT_BINARY_DIR}/shell")
set(shell_art "${CMAKE_CURRENT_SOURCE_DIR}/shell/art")
set(system_logo "${CMAKE_SOURCE_DIR}/kernel/gfx/icons/winlogo")
set(shell_icon "${shell_made}/shell.ico")
add_custom_command(
    OUTPUT "${shell_icon}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${shell_made}"
    COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/program_art.py" ico
            "${system_logo}.txt" "${system_logo}16.txt" "${shell_icon}"
    DEPENDS "${CMAKE_SOURCE_DIR}/tools/program_art.py" "${CMAKE_SOURCE_DIR}/tools/icon_gen.py"
            "${system_logo}.txt" "${system_logo}16.txt"
    COMMENT "Drawing the shell's icon"
    VERBATIM)
# Each of the shell's pictures: its number, the art it is drawn from and the
# directory that art is in. The Start menu's Documents row borrows the folder's
# until its own is drawn (PROVISIONAL). A local build with Windows 95's
# assets shows Explorer's and SHELL32's instead, with Explorer's Start logo
# and banner as BITMAPs 1 and 2, which the shell draws its own in place of
# where they are missing (win95-assets.sh). Icon 14, the Control Panel's, is
# Windows 95's Settings picture there until its own is taken (PROVISIONAL).
set(shell_win95 "${FOREVER95_WIN95_ASSETS}/shell")
if(FOREVER95_WIN95_ASSETS AND EXISTS "${shell_win95}/MANIFEST")
    message(STATUS "drawing the shell in Windows 95's pictures")
    set(shell_icons)
    set(shell_rc_lines)
    foreach(picture IN ITEMS "1:computer" "2:computer" "3:bin" "4:programs" "5:documents"
                             "6:settings" "7:help" "8:run" "9:shutdown" "10:folder"
                             "11:document" "12:taskbar" "13:binfull" "14:settings")
        string(REPLACE ":" ";" parts "${picture}")
        list(GET parts 0 number)
        list(GET parts 1 name)
        list(APPEND shell_icons "${shell_win95}/${name}.ico")
        string(APPEND shell_rc_lines "${number} ICON \"${shell_win95}/${name}.ico\"\n")
    endforeach()
    list(APPEND shell_icons "${shell_win95}/logo.bmp" "${shell_win95}/banner.bmp")
    string(APPEND shell_rc_lines "1 BITMAP \"${shell_win95}/logo.bmp\"\n"
                                 "2 BITMAP \"${shell_win95}/banner.bmp\"\n")
    # What a folder window's Help calls the system (SHELL_STRING_ABOUT_ in shell.h):
    # Explorer's words, "About Windows 95" and a box named "About Windows" (pix W62).
    string(APPEND shell_rc_lines "STRINGTABLE\nBEGIN\n    64, \"&About Windows 95\"\n"
                                 "    65, \"Windows\"\nEND\n")
else()
    set(shell_icons "${shell_icon}")
    set(shell_rc_lines "1 ICON \"${shell_icon}\"\n")
    # Nothing follows the '#', so the box leaves its first line empty: its
    # second names the system already.
    string(APPEND shell_rc_lines
        "STRINGTABLE\nBEGIN\n    64, \"&About Forever95\"\n    65, \"Forever95#\"\n"
        "    66, \"An operating system for DOS and classic Windows applications\"\nEND\n")
    foreach(picture IN ITEMS "2:computer:shell" "3:bin:shell" "4:programs:shell" "5:folder:shell"
                             "6:settings:shell" "7:help:shell" "8:run:shell" "9:shut_down:shell"
                             "10:folder:shell" "11:document:shell" "12:taskbar:shell"
                             "13:binfull:shell" "14:control_panel:shell")
        string(REPLACE ":" ";" parts "${picture}")
        list(GET parts 0 number)
        list(GET parts 1 art_name)
        list(GET parts 2 art_dir)
        set(art "${CMAKE_CURRENT_SOURCE_DIR}/${art_dir}/art")
        set(icon "${shell_made}/${art_dir}_${art_name}.ico")
        if(NOT "${icon}" IN_LIST shell_icons)
            add_custom_command(
                OUTPUT "${icon}"
                COMMAND ${CMAKE_COMMAND} -E make_directory "${shell_made}"
                COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/program_art.py" ico
                        "${art}/${art_name}.txt" "${art}/${art_name}16.txt" "${icon}"
                DEPENDS "${CMAKE_SOURCE_DIR}/tools/program_art.py"
                        "${CMAKE_SOURCE_DIR}/tools/icon_gen.py" "${art}/${art_name}.txt"
                        "${art}/${art_name}16.txt"
                COMMENT "Drawing the shell's ${art_name} picture"
                VERBATIM)
            list(APPEND shell_icons "${icon}")
        endif()
        string(APPEND shell_rc_lines "${number} ICON \"${icon}\"\n")
    endforeach()
endif()
# The folder windows' toolbar pictures (ADR-227): 27 of 16x16 in COMCTL32's
# order, its standard ones then its views', those a folder window shows drawn
# here and the others left empty; BITMAP 3 in both builds. A local build with
# Windows 95's assets takes COMCTL32's own two strips instead (win95-assets.sh).
if(FOREVER95_WIN95_ASSETS AND EXISTS "${shell_win95}/toolbar.bmp")
    set(toolbar_strip "${shell_win95}/toolbar.bmp")
else()
    set(toolbar_strip "${shell_made}/toolbar.bmp")
    add_custom_command(
        OUTPUT "${toolbar_strip}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${shell_made}"
        COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/program_art.py" bmp
                "${shell_art}/toolbar.txt" "${toolbar_strip}"
        DEPENDS "${CMAKE_SOURCE_DIR}/tools/program_art.py" "${CMAKE_SOURCE_DIR}/tools/icon_gen.py"
                "${shell_art}/toolbar.txt"
        COMMENT "Drawing the folder windows' toolbar"
        VERBATIM)
endif()
list(APPEND shell_icons "${toolbar_strip}")
string(APPEND shell_rc_lines "3 BITMAP \"${toolbar_strip}\"\n")
# The folder windows' menu help (helps.txt): the shell's own words, or, in a
# local build with Windows 95's assets, SHELL32's and Explorer's.
set(shell_helps "${CMAKE_CURRENT_SOURCE_DIR}/shell/helps.txt")
set(shell_helps_rc "${shell_made}/helps.rc")
set(shell_helps_from)
if(FOREVER95_WIN95_ASSETS AND EXISTS "${FOREVER95_WIN95_ASSETS}/shell32/SHELL32.DLL"
   AND EXISTS "${shell_win95}/EXPLORER.EXE")
    set(shell_helps_from "${FOREVER95_WIN95_ASSETS}/shell32/SHELL32.DLL"
                         "${shell_win95}/EXPLORER.EXE")
endif()
file(MAKE_DIRECTORY "${shell_made}")
execute_process(
    COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_SOURCE_DIR}/tools/shell_helps.py" rc
            "${shell_helps}" "${shell_helps_rc}" ${shell_helps_from}
    RESULT_VARIABLE shell_helps_result)
if(NOT shell_helps_result EQUAL 0)
    message(FATAL_ERROR "the folder windows' menu help could not be made")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${shell_helps}"
             "${CMAKE_SOURCE_DIR}/tools/shell_helps.py" "${CMAKE_SOURCE_DIR}/tools/shell32_about.py"
             ${shell_helps_from})
file(READ "${shell_helps_rc}" shell_helps_lines)
string(APPEND shell_rc_lines "${shell_helps_lines}")
set(shell_resources "${shell_made}/shell.rc")
forever95_write_if_changed("${shell_resources}" "${shell_rc_lines}")

# The views (ADR-219) are compiled into the shell, which lists their imports in its own.
set(views_dir "${CMAKE_CURRENT_SOURCE_DIR}/views")
forever95_build_program(
    NAME SHELL.EXE
    DIRECTORY shell
    SOURCES shell.c start.c tray.c notify.c desktop.c banner.c folders.c folder.c icons.c
            type_icon.c folder_text.c streams.c fileops.c progman.c progman_parse.c ../views/views.c
            ../views/listview.c ../views/header.c ../views/tabs.c ../views/tips.c ../views/status.c
            ../views/toolbar.c ../views/icon_layout.c ../../kernel/win32/shell32/link_read.c
            ../vmhost/pif.c
    IMPORTS kernel32.def user32.def gdi32.def shell32.def advapi32.def
    HEADERS "${views_dir}/views.h" "${views_dir}/icon_layout.h"
            "${CMAKE_SOURCE_DIR}/kernel/win32/shell32/link_read.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/shell/progman_parse.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/shell/type_icon.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/vmhost/include/pif.h"
    RESOURCES "${shell_resources}"
    RESOURCE_INPUTS ${shell_icons}
    OUT_VARIABLE program)
set(FOREVER95_SHELL_PROGRAM "${program}" PARENT_SCOPE)
