# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

# Native components (ADR-176), in every tree: each links the runtime, which
# is Microkit's interface, sDDF's operating system layer and the event loop
# over the kernel's component calls.

add_library(forever95_component_runtime OBJECT
    runtime/crt0.S
    runtime/calls.c
    runtime/microkit.c
    runtime/sddf.c
    runtime/string.c
    runtime/time.c
    "${CMAKE_SOURCE_DIR}/kernel/libk/memory.c")
target_include_directories(forever95_component_runtime PUBLIC include runtime)
target_compile_options(forever95_component_runtime PUBLIC ${FOREVER95_COMPONENT_FLAGS})
# Without loop pattern recognition, which would turn the loops of a memcpy into
# calls of it.
set_source_files_properties(runtime/string.c PROPERTIES
    COMPILE_OPTIONS -fno-tree-loop-distribute-patterns)
set_source_files_properties("${CMAKE_SOURCE_DIR}/kernel/libk/memory.c" PROPERTIES
    COMPILE_OPTIONS -fno-tree-loop-distribute-patterns
    INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/kernel/libk")

forever95_build_component(
    NAME hello.elf
    DIRECTORY hello
    SOURCES hello.c
    OUT_VARIABLE hello)
set(FOREVER95_COMPONENT_HELLO "${hello}" PARENT_SCOPE)

# Components the tests boot, each holding one rule of the component calls.
forever95_build_component(
    NAME win32_call.elf
    DIRECTORY tests
    SOURCES win32_call.c
    OUT_VARIABLE win32_call)
set(FOREVER95_COMPONENT_WIN32_CALL "${win32_call}" PARENT_SCOPE)
forever95_build_component(
    NAME scribble.elf
    DIRECTORY tests
    SOURCES scribble.c
    OUT_VARIABLE scribble)
set(FOREVER95_COMPONENT_SCRIBBLE "${scribble}" PARENT_SCOPE)
forever95_build_component(
    NAME modread.elf
    DIRECTORY tests
    SOURCES modread.c test_print.c
    OUT_VARIABLE modread)
set(FOREVER95_COMPONENT_MODREAD "${modread}" PARENT_SCOPE)

foreach(component IN ITEMS ping pong late raw_notify server client kick raw_call writer reader
                          vandal queue_server queue_client doomed stuck toyfs restart_server
                          restart_client ports noports pciports irqtest irqkick raw_ack dmaprobe
                          dmapeer sndclient sndmisuse nobios display_probe waiter waitasker
                          rtltimer ne2kirq twokicks timeouts once keeper memories randoms leaver toynet)
    forever95_build_component(
        NAME ${component}.elf
        DIRECTORY tests
        SOURCES ${component}.c test_print.c
        OUT_VARIABLE ${component})
endforeach()

# The display driver (ADR-403): VBE through the BIOS, and the desktop presented.
forever95_build_component(
    NAME display.elf
    DIRECTORY display
    SOURCES display.c vbe.c present.c "${CMAKE_CURRENT_SOURCE_DIR}/bios/real_mode.c"
    INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}/bios"
    OUT_VARIABLE display)
forever95_build_system(
    NAME display
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/display.system"
    COMPONENTS "${display}")
# The same driver told to show the desktop in the boot loader's framebuffer.
forever95_build_system(
    NAME display_adopt
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/display.system"
    COMPONENTS "${display}"
    SECTIONS "display:.display_config=${CMAKE_CURRENT_SOURCE_DIR}/tests/display_adopt.txt")

# The BIOS from a component (ADR-401): its calls through the real interrupt table.
forever95_build_component(
    NAME biosprobe.elf
    DIRECTORY tests
    SOURCES biosprobe.c test_print.c "${CMAKE_CURRENT_SOURCE_DIR}/bios/real_mode.c"
    INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}/bios"
    OUT_VARIABLE biosprobe)

# The RAM disk (ADR-180), which serves the disk a boot carries.
forever95_build_component(
    NAME ramdisk.elf
    DIRECTORY ramdisk
    SOURCES ramdisk.c disk_image.c
    OUT_VARIABLE ramdisk)
set(FOREVER95_COMPONENT_RAMDISK "${ramdisk}" PARENT_SCOPE)
# The IDE disk (ADR-194): the primary channel's master, by polled ATA PIO.
forever95_build_component(
    NAME ata.elf
    DIRECTORY ata
    SOURCES ata.c
    OUT_VARIABLE ata)
# The CD-ROM drives (ADR-465): the secondary channel's, by polled ATAPI PIO.
forever95_build_component(
    NAME atapi.elf
    DIRECTORY atapi
    SOURCES atapi.c
    OUT_VARIABLE atapi)
# The CD server (ADR-466): a disc's ISO 9660 and Joliet, read only, over the ATAPI component.
forever95_build_component(
    NAME cdfs.elf
    DIRECTORY cdfs
    SOURCES cdfs.c iso9660.c "${CMAKE_SOURCE_DIR}/components/fat/match.c"
            "${CMAKE_SOURCE_DIR}/kernel/win32/codepage.c"
    INCLUDES "${CMAKE_SOURCE_DIR}/kernel/win32" "${CMAKE_SOURCE_DIR}/components/fat"
    OUT_VARIABLE cdfs)
# The Sound Blaster 16 (ADR-384): sDDF's sound class over its 16-bit DMA.
forever95_build_component(
    NAME sb16.elf
    DIRECTORY sb16
    SOURCES sb16.c
    OUT_VARIABLE sb16)
set(FOREVER95_COMPONENT_SB16 "${sb16}" PARENT_SCOPE)
# The FM chip (ADR-729): an OPL2 or OPL3 at 388h, which plays the register writes it is given.
forever95_build_component(
    NAME fm.elf
    DIRECTORY fm
    SOURCES fm.c
    OUT_VARIABLE fm)
set(FOREVER95_COMPONENT_FM "${fm}" PARENT_SCOPE)

# The RTL8139's driver (ADR-692), over sDDF's network class (ADR-691).
forever95_build_component(
    NAME rtl8139.elf
    DIRECTORY rtl8139
    SOURCES rtl8139.c rx_ring.c
    OUT_VARIABLE rtl8139)
# The audio server (ADR-386): sDDF's virtualiser between the kernel and a sound driver.
forever95_build_component(
    NAME audio.elf
    DIRECTORY audio
    SOURCES audio.c mixer.c
    OUT_VARIABLE audio)
set(FOREVER95_COMPONENT_AUDIO "${audio}" PARENT_SCOPE)
forever95_build_component(
    NAME ataclient.elf
    DIRECTORY tests
    SOURCES ataclient.c test_print.c
    OUT_VARIABLE ataclient)
forever95_build_component(
    NAME cdclient.elf
    DIRECTORY tests
    SOURCES cdclient.c test_print.c
    OUT_VARIABLE cdclient)
forever95_build_component(
    NAME blkclient.elf
    DIRECTORY tests
    SOURCES blkclient.c test_print.c
    OUT_VARIABLE blkclient)
forever95_build_disk(
    NAME blocks
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/blocks.txt"
    OUT_VARIABLE blocks_disk)
set(FOREVER95_DISK_BLOCKS "${blocks_disk}" PARENT_SCOPE)

# The FAT server (ADR-178, ADR-181), with FatFs inside: FatFs's files are
# checked against their pins and copied into the build, with our patches
# applied to the copies in their numbered order, and the copies are what is
# compiled, so the tree's are never edited to build. Upstream's ffconf.h
# stays behind: the server's own is beside its sources.
set(fatfs_dir "${CMAKE_CURRENT_BINARY_DIR}/fatfs")
set(fatfs_files ff.c ff.h diskio.h ffunicode.c)
set(fatfs_outputs "")
set(fatfs_inputs "")
foreach(file IN LISTS fatfs_files)
    list(APPEND fatfs_outputs "${fatfs_dir}/${file}")
    list(APPEND fatfs_inputs "${CMAKE_SOURCE_DIR}/third_party/fatfs/${file}")
endforeach()
file(GLOB fatfs_patches CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/third_party/fatfs/patches/*.patch")
list(SORT fatfs_patches)
set(fatfs_patch_arguments "")
foreach(patch IN LISTS fatfs_patches)
    list(APPEND fatfs_patch_arguments --patch "${patch}")
endforeach()
add_custom_command(
    OUTPUT ${fatfs_outputs}
    COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_SOURCE_DIR}/tools/third_party.py" copy
            "${CMAKE_SOURCE_DIR}/third_party/fatfs/SOURCE.txt" "${fatfs_dir}" ${fatfs_files}
            ${fatfs_patch_arguments}
    DEPENDS ${fatfs_inputs} ${fatfs_patches} "${CMAKE_SOURCE_DIR}/third_party/fatfs/SOURCE.txt"
            "${CMAKE_SOURCE_DIR}/tools/third_party.py"
    COMMENT "Copying FatFs, checked against its pins, with our patches"
    VERBATIM)
# The host's tests build the same copies (tests/host_fat).
add_custom_target(fatfs_copies DEPENDS ${fatfs_outputs})
set(FOREVER95_FATFS_DIR "${fatfs_dir}" PARENT_SCOPE)
forever95_build_component(
    NAME fat.elf
    DIRECTORY fat
    SOURCES fat.c files.c sharing.c entries.c search.c match.c diskio.c names.c partition.c
            sectors.c
            "${CMAKE_SOURCE_DIR}/kernel/win32/codepage.c"
            "${CMAKE_SOURCE_DIR}/kernel/win32/calendar.c"
            "${fatfs_dir}/ff.c" "${fatfs_dir}/ffunicode.c"
    INCLUDES "${fatfs_dir}" "${CMAKE_SOURCE_DIR}/kernel/win32"
    OUT_VARIABLE fat)
set(FOREVER95_COMPONENT_FAT "${fat}" PARENT_SCOPE)
# The FAT server as a test boots it to see it end (ADR-184): a request that
# names \DIE ends it unanswered, as a crash would.
forever95_build_component(
    NAME fat_dies.elf
    DIRECTORY fat
    SOURCES fat.c files.c sharing.c entries.c search.c match.c diskio.c names.c partition.c
            sectors.c
            "${CMAKE_SOURCE_DIR}/kernel/win32/codepage.c"
            "${CMAKE_SOURCE_DIR}/kernel/win32/calendar.c"
            "${fatfs_dir}/ff.c" "${fatfs_dir}/ffunicode.c"
    INCLUDES "${fatfs_dir}" "${CMAKE_SOURCE_DIR}/kernel/win32"
    DEFINES FAT_ENDS_ON_DIE
    OUT_VARIABLE fat_dies)
forever95_build_disk(
    NAME mount
    IDE
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/mount.txt"
    FILES "${CMAKE_SOURCE_DIR}/tests/disks/mount_rev.txt"
    OUT_VARIABLE mount_disk)
set(FOREVER95_DISK_MOUNT "${mount_disk}" PARENT_SCOPE)
# The disk the W95T probes run on: C:\W95T as the guest holds what they touch
# of it (forever95_add_w95t_test's DISK).
forever95_build_disk(
    NAME w95t
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/w95t.txt"
    FILES "${CMAKE_SOURCE_DIR}/tests/disks/w95t_rev.txt"
    OUT_VARIABLE w95t_disk)
# Q71INI's: the W95T disk and a C:\WINDOWS for INI files named without a path.
forever95_build_disk(
    NAME w95t_windows
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/w95t_windows.txt"
    FILES "${CMAKE_SOURCE_DIR}/tests/disks/w95t_rev.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_standin.txt"
    OUT_VARIABLE w95t_windows_disk)
# FindExecutableA's probe: that disk with a COMMAND.COM in C:\WINDOWS.
forever95_build_disk(
    NAME w95t_command
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/w95t_command.txt"
    FILES "${CMAKE_SOURCE_DIR}/tests/disks/w95t_windows.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_rev.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_standin.txt"
    OUT_VARIABLE w95t_command_disk)
# SHBrowseForFolderA's probe: that disk with the reference machine's folders.
forever95_build_disk(
    NAME w95t_bff
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/w95t_bff.txt"
    FILES "${CMAKE_SOURCE_DIR}/tests/disks/w95t_windows.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_rev.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_standin.txt"
    OUT_VARIABLE w95t_bff_disk)
# The wallpaper's probes: that disk with WIN.INI's [Desktop] as the reference held it.
forever95_build_disk(
    NAME w95t_wallpaper
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/w95t_wallpaper.txt"
    FILES "${CMAKE_SOURCE_DIR}/tests/disks/w95t_windows.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_rev.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_standin.txt"
    OUT_VARIABLE w95t_wallpaper_disk)
# The probes of SHAddToRecentDocs's: that disk with a Recent folder of one shortcut.
forever95_build_disk(
    NAME w95t_recent
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/w95t_recent.txt"
    FILES "${CMAKE_SOURCE_DIR}/tests/disks/w95t_windows.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_rev.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_standin.txt"
    OUT_VARIABLE w95t_recent_disk)
forever95_build_disk(
    NAME w95t_desktop
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/w95t_desktop.txt"
    FILES "${CMAKE_SOURCE_DIR}/tests/disks/w95t_windows.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_rev.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_standin.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/empty.txt"
    OUT_VARIABLE w95t_desktop_disk)
# The probes meant for the reference's pruned copy B: the W95T disk with its marker.
forever95_build_disk(
    NAME w95t_copyb
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/w95t_copyb.txt"
    FILES "${CMAKE_SOURCE_DIR}/tests/disks/w95t.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_rev.txt"
    OUT_VARIABLE w95t_copyb_disk)
# The probes of copy B run under our shell (ADR-222): that disk and the folders
# SHELL.EXE reads.
forever95_build_disk(
    NAME w95t_shell
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/w95t_shell.txt"
    FILES "${CMAKE_SOURCE_DIR}/tests/disks/w95t_copyb.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_rev.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_shell_folders.txt"
    OUT_VARIABLE w95t_shell_disk)
# The desktop's labels over a wallpaper (Q100WLAB): the shell's disk with WIN.INI's [Desktop].
forever95_build_disk(
    NAME w95t_shell_wallpaper
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/w95t_shell_wallpaper.txt"
    FILES "${CMAKE_SOURCE_DIR}/tests/disks/w95t_shell.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_copyb.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_rev.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_shell_folders.txt"
    OUT_VARIABLE w95t_shell_wallpaper_disk)
# COMDLG32's probes of copy B (Q99FLAGS): the shell's disk with a shortcut to Notepad.
forever95_build_disk(
    NAME w95t_cdlg
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/w95t_cdlg.txt"
    FILES "${CMAKE_SOURCE_DIR}/tests/disks/w95t_shell.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_copyb.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_rev.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_shell_folders.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/w95t_standin.txt"
    OUT_VARIABLE w95t_cdlg_disk)
# SHOTS' folder modes under our shell (ADR-231): copy B as run 11's third boot
# found it, with its fixtures, and the Recycle Bin as two of the bin modes found it.
set(w95t_shots_files
    "${CMAKE_SOURCE_DIR}/tests/disks/w95t_copyb.txt"
    "${CMAKE_SOURCE_DIR}/tests/disks/w95t.txt"
    "${CMAKE_SOURCE_DIR}/tests/disks/w95t_rev.txt"
    "${CMAKE_SOURCE_DIR}/tests/disks/w95t_shell_folders.txt"
    "${CMAKE_SOURCE_DIR}/tests/disks/w95t_shots_picture.bmp"
    "${CMAKE_SOURCE_DIR}/w95tests/REF/OSR2/BIN/Q05TIMER.EXE")
forever95_build_disk(
    NAME w95t_shots
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/w95t_shots.txt"
    FILES ${w95t_shots_files}
    OUT_VARIABLE w95t_shots_disk)
foreach(bin_mode IN ITEMS b5 w22)
    forever95_build_disk(
        NAME w95t_shots_${bin_mode}
        MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/w95t_shots_${bin_mode}.txt"
        FILES "${CMAKE_SOURCE_DIR}/tests/disks/w95t_shots.txt" ${w95t_shots_files}
        OUT_VARIABLE w95t_shots_${bin_mode}_disk)
endforeach()
# The disk gui.notepad_file opens and saves a file on.
forever95_build_disk(
    NAME notepad
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/notepad.txt"
    FILES "${CMAKE_SOURCE_DIR}/tests/disks/notepad_note.txt"
    OUT_VARIABLE notepad_disk)
# The disk gui.shell runs on: its Start menu's list (ADR-186).
forever95_build_disk(
    NAME shell
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/shell.txt"
    FILES "${CMAKE_SOURCE_DIR}/tests/disks/shell_start.txt"
    OUT_VARIABLE shell_disk)
# gui.desktop_files': that disk and a desktop folder holding one document.
forever95_build_disk(
    NAME desktop_files
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/desktop_files.txt"
    FILES "${CMAKE_SOURCE_DIR}/tests/disks/shell.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/shell_start.txt"
    OUT_VARIABLE desktop_files_disk)
# shell.link_icon's: a document and a shortcut to it.
forever95_build_disk(
    NAME link_icon
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/link_icon.txt"
    FILES "${CMAKE_SOURCE_DIR}/tests/disks/shell_start.txt"
    OUT_VARIABLE link_icon_disk)
# The folder windows' tests' disk (ADR-227): the shell's folders, and folders of
# 0, 5, 13 and 40 files as run 11's FIX11 held them.
forever95_build_disk(
    NAME folders
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/folders.txt"
    FILES "${CMAKE_SOURCE_DIR}/tests/disks/shell_start.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/empty.txt"
          "${CMAKE_SOURCE_DIR}/tests/disks/folders.txt"
    OUT_VARIABLE folders_disk)
# The disk the hand images that carry C: boot with (forever95_add_hand_image's DISK),
# as the RAM disk's C.DSK and as the IDE disk each image comes with.
forever95_build_disk(
    NAME hand
    IDE
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/hand.txt"
    FILES "${CMAKE_SOURCE_DIR}/tests/disks/hand_readme.txt"
    OUT_VARIABLE hand_disk)
set(FOREVER95_DISK_HAND "${hand_disk}" PARENT_SCOPE)

# Start lists the tests boot (ADR-177).
forever95_build_system(
    NAME hello
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/hello.system"
    COMPONENTS "${hello}")
forever95_build_system(
    NAME order
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/order.system"
    COMPONENTS "${hello}" "${win32_call}")
forever95_build_system(
    NAME notify
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/notify.system"
    COMPONENTS "${ping}" "${pong}" "${late}" "${raw_notify}")
forever95_build_system(
    NAME ppc
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/ppc.system"
    COMPONENTS "${server}" "${client}" "${kick}" "${raw_call}")
forever95_build_system(
    NAME regions
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/regions.system"
    COMPONENTS "${writer}" "${reader}" "${vandal}"
    SECTIONS "reader:.test_config=${CMAKE_CURRENT_SOURCE_DIR}/tests/reader_config.txt")
forever95_build_system(
    NAME ioport
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/ioport.system"
    COMPONENTS "${ports}" "${noports}")
# A timed wait for one channel inside an entry point (ADR-572).
forever95_build_system(
    NAME wait_channel
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/wait_channel.system"
    COMPONENTS "${waiter}" "${waitasker}")
# PCI port grants (ADR-571): the IDE controller's bus-master slices, found at start.
# Time, memory, random bytes and leaving (ADR-694), and each rule of theirs broken.
forever95_build_system(
    NAME timer
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/timer.system"
    COMPONENTS "${timeouts}" "${once}" "${keeper}")
forever95_build_system(
    NAME leave
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/leave.system"
    COMPONENTS "${leaver}")
# NetBSD's network stack talking to itself (ADR-697), and again with its own
# checks of itself on, which takes compiling it a second time: in the serial
# tree alone, whose kernel serves components as the others' do.
set(network_sources
    "${CMAKE_CURRENT_SOURCE_DIR}/tcpip/host.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/tcpip/netbsd/fibers.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/tcpip/netbsd/fiber_switch.S"
    "${CMAKE_CURRENT_SOURCE_DIR}/tcpip/netbsd/net_heap.c")
forever95_build_netbsd(NAME stack OUT_VARIABLE netbsd_stack)
if(NOT FOREVER95_GUI)
    forever95_build_netbsd(NAME stack_checked DEFINES DIAGNOSTIC OUT_VARIABLE netbsd_stack_checked)
endif()
foreach(variant IN ITEMS "" _checked)
    if(NOT netbsd_stack${variant})
        continue()
    endif()
    set(SELF tcpip_self${variant})
    forever95_build_component(
        NAME ${SELF}.elf
        DIRECTORY tests
        SOURCES tcpip_self.c ${network_sources} "${netbsd_stack${variant}}"
        INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}/tcpip"
        OUT_VARIABLE self)
    # Much of NetBSD's kernel is there for files that ask for some of it.
    string(MAKE_C_IDENTIFIER "${SELF}.elf" target)
    target_link_options(component_${target} PRIVATE -Wl,--gc-sections)
    set(description "${CMAKE_CURRENT_BINARY_DIR}/${SELF}.system")
    configure_file(tests/tcpip_self.system.in "${description}" @ONLY)
    forever95_build_system(
        NAME ${SELF}
        SYSTEM "${description}"
        COMPONENTS "${self}" "${keeper}")
endforeach()

# NetBSD's parser of DNS messages (ADR-701). It is a program's code and not
# its kernel's, so it is compiled as this process's own, over stand-ins of ours
# for the few headers of a C library that it asks for.
set(names_parser
    "${FOREVER95_NETBSD_DIR}/lib/libc/nameser/ns_name.c"
    "${FOREVER95_NETBSD_DIR}/lib/libc/nameser/ns_parse.c")
set_source_files_properties(${names_parser} "${CMAKE_CURRENT_SOURCE_DIR}/tcpip/lookup.c" PROPERTIES
    INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/tcpip/dns/include;${FOREVER95_NETBSD_DIR}/include")
set_source_files_properties(${names_parser} PROPERTIES COMPILE_OPTIONS "-w;-ffunction-sections")

# The network process (ADR-698), and its clients in the tests.
forever95_build_component(
    NAME tcpip.elf
    DIRECTORY tcpip
    SOURCES tcpip.c server.c network.c address.c dhcp.c arp.c card.c own_card.c names.c lookup.c echo.c
            ${names_parser} ${network_sources} "${netbsd_stack}"
    OUT_VARIABLE tcpip)
target_link_options(component_tcpip_elf PRIVATE -Wl,--gc-sections)
foreach(CLIENT IN ITEMS netsockets)
    forever95_build_component(
        NAME ${CLIENT}.elf
        DIRECTORY tests
        SOURCES ${CLIENT}.c netclient.c test_print.c
        OUT_VARIABLE client)
    set(description "${CMAKE_CURRENT_BINARY_DIR}/${CLIENT}.system")
    configure_file(tests/tcpip_client.system.in "${description}" @ONLY)
    forever95_build_system(
        NAME ${CLIENT}
        SYSTEM "${description}"
        COMPONENTS "${tcpip}" "${client}")
endforeach()

# The same on the card (ADR-699), by an address from its network (ADR-700).
foreach(CLIENT IN ITEMS netaddress netnames nettalk)
    forever95_build_component(
        NAME ${CLIENT}.elf
        DIRECTORY tests
        SOURCES ${CLIENT}.c netservice.c netclient.c test_print.c
        OUT_VARIABLE client)
    set(description "${CMAKE_CURRENT_BINARY_DIR}/${CLIENT}.system")
    configure_file(tests/tcpip_card.system.in "${description}" @ONLY)
    forever95_build_system(
        NAME ${CLIENT}
        SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/rtl8139.system" "${description}"
        COMPONENTS "${rtl8139}" "${tcpip}" "${client}")
endforeach()
# What tools/net-try.sh needs, for a tree in which it is not built yet.
add_custom_target(net-try)
add_dependencies(net-try forever95.elf system_network component_rtl8139_elf_checked
                 component_tcpip_elf_checked program_WSOCK32_DLL program_ICMP_DLL
                 program_PING_EXE program_FETCH_EXE program_ANSWER_EXE)
# For as long as a cable takes to be pulled out and put back.
forever95_build_system(
    NAME nettalk_long
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/rtl8139.system" "${CMAKE_CURRENT_BINARY_DIR}/nettalk.system"
    COMPONENTS "${rtl8139}" "${tcpip}" "${client}"
    SECTIONS "nettalk:.talk_config=${CMAKE_CURRENT_SOURCE_DIR}/tests/talk_long.txt")

foreach(ALONE IN ITEMS memories randoms)
    set(description "${CMAKE_CURRENT_BINARY_DIR}/${ALONE}.system")
    configure_file(tests/alone.system.in "${description}" @ONLY)
    forever95_build_system(
        NAME ${ALONE}
        SYSTEM "${description}"
        COMPONENTS "${${ALONE}}")
endforeach()
foreach(rule IN ITEMS image inside channel random offer_image offer_shared offer_small offer_channel)
    set(MISUSE misuse_${rule})
    string(TOUPPER "${MISUSE}" define)
    forever95_build_component(
        NAME ${MISUSE}.elf
        DIRECTORY tests
        SOURCES misuse.c
        DEFINES ${define}
        OUT_VARIABLE misuse)
    set(description "${CMAKE_CURRENT_BINARY_DIR}/${MISUSE}.system")
    configure_file(tests/misuse.system.in "${description}" @ONLY)
    forever95_build_system(
        NAME ${MISUSE}
        SYSTEM "${description}"
        COMPONENTS "${misuse}" "${randoms}")
endforeach()
forever95_build_system(
    NAME pci_ports
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/pci_ports.system"
    COMPONENTS "${pciports}")
# PCI cards' interrupts (ADR-690): one card's, and two cards' on one line.
forever95_build_system(
    NAME pci_irq
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/pci_irq.system"
    COMPONENTS "${rtltimer}")
forever95_build_system(
    NAME pci_irq_shared
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/pci_irq_shared.system"
    COMPONENTS "${rtltimer}" "${ne2kirq}" "${twokicks}")
# The RTL8139's driver with each of the tests' network clients (ADR-692): one
# description of a client's side, by the client's name.
foreach(NET_CLIENT IN ITEMS netcard netdhcp netecho netburst netlink netagain)
    forever95_build_component(
        NAME ${NET_CLIENT}.elf
        DIRECTORY tests
        SOURCES ${NET_CLIENT}.c netkit.c netpeer.c test_print.c
        OUT_VARIABLE client)
    set(description "${CMAKE_CURRENT_BINARY_DIR}/${NET_CLIENT}.system")
    configure_file(tests/net_client.system.in "${description}" @ONLY)
    forever95_build_system(
        NAME ${NET_CLIENT}
        SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/rtl8139.system" "${description}"
        COMPONENTS "${rtl8139}" "${client}")
endforeach()
# And with one that measures it, beside a component that never waits.
forever95_build_component(
    NAME netspeed.elf
    DIRECTORY tests
    SOURCES netspeed.c netkit.c netpeer.c test_print.c
    OUT_VARIABLE netspeed)
forever95_build_component(
    NAME busy.elf
    DIRECTORY tests
    SOURCES busy.c
    OUT_VARIABLE busy)
forever95_build_system(
    NAME netspeed
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/rtl8139.system" "${CMAKE_CURRENT_SOURCE_DIR}/tests/netspeed.system"
    COMPONENTS "${rtl8139}" "${busy}" "${netspeed}")
# The BIOS's megabyte and the unowned ports, and the BIOS refused without them (ADR-401).
forever95_build_system(
    NAME bios
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/bios.system"
    COMPONENTS "${biosprobe}" "${nobios}")
# The display protocol (ADR-402): a display server of the tests' own.
forever95_build_system(
    NAME display_probe
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/display_probe.system"
    COMPONENTS "${display_probe}")
# Interrupts for components (ADR-380): the Sound Blaster 16's, raised when asked.
forever95_build_system(
    NAME irq
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/irq.system"
    COMPONENTS "${irqtest}" "${irqkick}" "${raw_ack}")
# The tunes the sound tests play (ADR-382), each made into the section its
# player reads; the harness holds the recording to the same file.
foreach(tune IN ITEMS arpeggio_s16 arpeggio_u8 tone_s16)
    set(tune_section "${CMAKE_CURRENT_BINARY_DIR}/tunes/${tune}.bin")
    add_custom_command(
        OUTPUT "${tune_section}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/tunes"
        COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_SOURCE_DIR}/tools/sound_check.py" section
                "${CMAKE_SOURCE_DIR}/tests/sound/${tune}.txt" "${tune_section}"
        DEPENDS "${CMAKE_SOURCE_DIR}/tests/sound/${tune}.txt"
                "${CMAKE_SOURCE_DIR}/tools/sound_check.py"
        COMMENT "Making the tune ${tune}"
        VERBATIM)
endforeach()
# Sound through the Sound Blaster 16 (ADR-383, ADR-384): its driver and a
# client playing a tune, once for each tune.
forever95_build_system(
    NAME sound_s16
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/sound.system"
    COMPONENTS "${sb16}" "${sndclient}"
    SECTIONS "sndclient:.sound_tune=${CMAKE_CURRENT_BINARY_DIR}/tunes/arpeggio_s16.bin")
forever95_build_system(
    NAME sound_u8
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/sound.system"
    COMPONENTS "${sb16}" "${sndclient}"
    SECTIONS "sndclient:.sound_tune=${CMAKE_CURRENT_BINARY_DIR}/tunes/arpeggio_u8.bin")
forever95_build_system(
    NAME sound_tail
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/sound.system"
    COMPONENTS "${sb16}" "${sndclient}"
    SECTIONS "sndclient:.sound_tune=${CMAKE_CURRENT_BINARY_DIR}/tunes/tone_s16.bin")
# The driver asked for what it must refuse, then the same tone (ADR-384).
forever95_build_system(
    NAME sound_misuse
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/sound_misuse.system"
    COMPONENTS "${sb16}" "${sndmisuse}"
    SECTIONS "sndmisuse:.sound_tune=${CMAKE_CURRENT_BINARY_DIR}/tunes/tone_s16.bin")
# The wave device (ADR-386): the driver and the audio server, which offers the kernel its queues.
forever95_build_system(
    NAME wave
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/wave.system"
    COMPONENTS "${sb16}" "${audio}")
# Drive C: beside the wave device, for WINMM's tests that play files (ADR-388).
forever95_build_system(
    NAME wave_c
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/wave_c.system"
    COMPONENTS "${ramdisk}" "${fat}" "${sb16}" "${audio}")
# The FM chip's driver (ADR-729), alone, and beside drive C: for WINMM's songs (ADR-731).
forever95_build_system(
    NAME fm
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/fm.system"
    COMPONENTS "${fm}")
forever95_build_system(
    NAME fm_c
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_drive.system"
           "${CMAKE_CURRENT_SOURCE_DIR}/system/fm.system"
    COMPONENTS "${ramdisk}" "${fat}" "${fm}")
# DMA memory (ADR-381): a region two components are told the physical address of.
forever95_build_system(
    NAME dma
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/dma.system"
    COMPONENTS "${dmaprobe}" "${dmapeer}")
forever95_build_system(
    NAME stuck
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/stuck.system"
    COMPONENTS "${doomed}" "${stuck}")
forever95_build_system(
    NAME queue
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/queue.system"
    COMPONENTS "${queue_server}" "${queue_client}")
forever95_build_system(
    NAME ramdisk
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/ramdisk.system"
    COMPONENTS "${ramdisk}" "${blkclient}")
forever95_build_system(
    NAME toyfs
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/toyfs.system"
    COMPONENTS "${toyfs}")
forever95_build_system(
    NAME restart
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/restart.system"
    COMPONENTS "${restart_server}" "${restart_client}")

# The network (ADR-697): the card's driver and the network process, alone here
# and merged with others below. A machine without the card boots as before.
set(network_system "${CMAKE_CURRENT_SOURCE_DIR}/system/rtl8139.system"
                   "${CMAKE_CURRENT_SOURCE_DIR}/system/network.system")
set(network "${rtl8139}" "${tcpip}")
forever95_build_system(
    NAME network
    SYSTEM ${network_system}
    COMPONENTS ${network})
# The network process with no card, for programs that talk on this machine alone
# (ADR-702), and a toy one in its place.
forever95_build_system(
    NAME network_alone
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/network_alone.system"
    COMPONENTS "${tcpip}")
forever95_build_system(
    NAME toynet
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/toynet.system"
    COMPONENTS "${toynet}")

# Drive C: (ADR-178), the RAM disk and the FAT server.
forever95_build_system(
    NAME c_drive
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_drive.system"
    COMPONENTS "${ramdisk}" "${fat}")
# The same with the network beside it, for a program that has files for it.
forever95_build_system(
    NAME c_drive_network
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_drive.system" ${network_system}
    COMPONENTS "${ramdisk}" "${fat}" ${network})
forever95_build_system(
    NAME c_drive_network_alone
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_drive.system"
           "${CMAKE_CURRENT_SOURCE_DIR}/system/network_alone.system"
    COMPONENTS "${ramdisk}" "${fat}" "${tcpip}")
# Drive C: on the IDE disk (ADR-194), the ATA component and the FAT server.
forever95_build_system(
    NAME c_ide
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_ide.system"
    COMPONENTS "${ata}" "${fat}")
# The same with the network, for settings of it that are still there at the next start (ADR-714).
forever95_build_system(
    NAME c_ide_network
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_ide.system" ${network_system}
    COMPONENTS "${ata}" "${fat}" ${network})
# Drive C: on the IDE disk, or on the RAM disk when the machine has none
# (ADR-194): the hand images'.
forever95_build_system(
    NAME c_drive_ide
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_drive_ide.system"
    COMPONENTS "${ata}" "${ramdisk}" "${fat}")
# The same with the wave device beside it (ADR-386), for hand.shell's sound.
forever95_build_system(
    NAME c_drive_ide_sound
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_drive_ide_sound.system"
    COMPONENTS "${ata}" "${ramdisk}" "${fat}" "${sb16}" "${audio}")
# The letter E for a CD server, whose own is D.
set(cdfs_e_config "${CMAKE_CURRENT_BINARY_DIR}/cdfs_e_config")
forever95_write_if_changed("${cdfs_e_config}" "E")
# The hand images' (ADR-403): those two, the display driver beside each.
if(FOREVER95_GUI)
    # C: on the RAM disk beside the display driver, for the display settings'
    # test, whose wallpaper is a file (ADR-405).
    forever95_build_system(
        NAME display_c_drive
        SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_drive.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/display.system"
        COMPONENTS "${ramdisk}" "${fat}" "${display}")
    # The same with the network, for pictures of the programs about it (ADR-714).
    forever95_build_system(
        NAME display_network
        SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_drive.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/display.system" ${network_system}
        COMPONENTS "${ramdisk}" "${fat}" "${display}" ${network})
    forever95_build_system(
        NAME hand_ide
        SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_drive_ide.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/display.system"
        COMPONENTS "${ata}" "${ramdisk}" "${fat}" "${display}")
    # hand.shell's has the CD-ROM drive too, as D: (ADR-467), its own disc in it.
    forever95_build_system(
        NAME hand_ide_sound
        SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_drive_ide_sound.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/fm.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/display.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/cd.system"
        COMPONENTS "${ata}" "${ramdisk}" "${fat}" "${sb16}" "${audio}" "${fm}" "${display}"
                   "${atapi}" "${cdfs}")
    # The same with the network (ADR-697), for a boot straight into one
    # program (release-qemu, ADR-418).
    forever95_build_system(
        NAME release_qemu
        SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_drive_ide_sound.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/fm.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/display.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/cd.system"
               ${network_system}
        COMPONENTS "${ata}" "${ramdisk}" "${fat}" "${sb16}" "${audio}" "${fm}" "${display}"
                   "${atapi}" "${cdfs}" ${network})
    # The live CD's (ADR-418): C: on the RAM disk alone, so that a PC's own
    # disks are never touched, the wave device, the display driver, the live CD's
    # drive as D:, a second one, for a program's own CD, as E:, and the network.
    forever95_build_system(
        NAME live
        SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_drive.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/sound.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/fm.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/display.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/cd2.system"
               ${network_system}
        COMPONENTS "${ramdisk}" "${fat}" "${sb16}" "${audio}" "${fm}" "${display}" "${atapi}"
                   "${cdfs}" ${network}
        SECTIONS "cdfs_slave:.cdfs_config=${cdfs_e_config}")
endif()
# Drives C: and D: (ADR-195): a second FAT server, the same image told the
# letter D by its one-byte .fat_config section, serves the primary channel's
# slave beside C: on the RAM disk, or beside C: on the master.
set(fat_d_config "${CMAKE_CURRENT_BINARY_DIR}/fat_d_config")
forever95_write_if_changed("${fat_d_config}" "D")
forever95_build_system(
    NAME c_drive_d_ide
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_drive_d_ide.system"
    COMPONENTS "${ramdisk}" "${ata}" "${fat}"
    SECTIONS "fat_d:.fat_config=${fat_d_config}")
forever95_build_system(
    NAME c_ide_d_ide
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_ide_d_ide.system"
    COMPONENTS "${ata}" "${fat}"
    SECTIONS "fat_d:.fat_config=${fat_d_config}")
# Drives C: and D: as c_drive_d_ide's, and the CD-ROM drive as E:, the letter after them, as
# the reference machine had its drives (ADR-468).
forever95_build_system(
    NAME c_drive_d_ide_cd
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_drive_d_ide.system"
           "${CMAKE_CURRENT_SOURCE_DIR}/system/cd.system"
    COMPONENTS "${ramdisk}" "${ata}" "${fat}" "${atapi}" "${cdfs}"
    SECTIONS "fat_d:.fat_config=${fat_d_config}" "cdfs:.cdfs_config=${cdfs_e_config}")
# Drives C: and D: on the primary channel's two disks, and after them the
# letters of the secondary channel's two CD-ROM drives, whichever are there
# (ADR-467), for a test that installs a program from a disc.
set(cdfs_f_config "${CMAKE_CURRENT_BINARY_DIR}/cdfs_f_config")
forever95_write_if_changed("${cdfs_f_config}" "F")
forever95_build_system(
    NAME c_ide_d_ide_cd
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_ide_d_ide.system"
           "${CMAKE_CURRENT_SOURCE_DIR}/system/cd2.system"
    COMPONENTS "${ata}" "${fat}" "${atapi}" "${cdfs}"
    SECTIONS "fat_d:.fat_config=${fat_d_config}" "cdfs:.cdfs_config=${cdfs_e_config}"
             "cdfs_slave:.cdfs_config=${cdfs_f_config}")
# The list Setup's CD starts a PC with (ADR-603): the disk it prepares as C:,
# a second one as D:, the CD-ROM drives after them as E: and F:, where the CD
# is, and the display driver, as nothing of the PC's own sets a screen up.
if(FOREVER95_GUI)
    forever95_build_system(
        NAME setup_cd
        SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_ide_d_ide.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/cd2.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/display.system"
        COMPONENTS "${ata}" "${fat}" "${atapi}" "${cdfs}" "${display}"
        SECTIONS "fat_d:.fat_config=${fat_d_config}" "cdfs:.cdfs_config=${cdfs_e_config}"
                 "cdfs_slave:.cdfs_config=${cdfs_f_config}")
endif()
# An installed system's, which F95 starts from DOS (ADR-450): C: on the IDE
# disk, the CD-ROM drives after it as D: and E:, the wave device, the display
# driver and the network (ADR-711), which a PC without the card has none of in
# memory. On a PC with two hard disks (ADR-458) the second is D:, and the CD-ROM
# drives are E: and F:; that is the preinstalled machine's (ADR-418) as well,
# whose D: is a person's own disk when there is one.
if(FOREVER95_GUI)
    forever95_build_system(
        NAME installed
        SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_ide.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/cd2.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/sound.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/fm.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/display.system"
               ${network_system}
        COMPONENTS "${ata}" "${fat}" "${atapi}" "${cdfs}" "${sb16}" "${audio}" "${fm}" "${display}"
                   ${network}
        SECTIONS "cdfs_slave:.cdfs_config=${cdfs_e_config}")
    forever95_build_system(
        NAME installed_two_disks
        SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_ide_d_ide.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/cd2.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/sound.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/fm.system"
               "${CMAKE_CURRENT_SOURCE_DIR}/system/display.system"
               ${network_system}
        COMPONENTS "${ata}" "${fat}" "${atapi}" "${cdfs}" "${sb16}" "${audio}" "${fm}" "${display}"
                   ${network}
        SECTIONS "fat_d:.fat_config=${fat_d_config}" "cdfs:.cdfs_config=${cdfs_e_config}"
                 "cdfs_slave:.cdfs_config=${cdfs_f_config}")
endif()
# The ATA component asked by a client of its block calls alone.
forever95_build_system(
    NAME ata_blocks
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/ata_blocks.system"
    COMPONENTS "${ata}" "${ataclient}")
# The same with no PCI grant: programmed I/O and the interrupt (ADR-573).
forever95_build_system(
    NAME ata_pio
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/ata_pio.system"
    COMPONENTS "${ata}" "${ataclient}")
# The disk the primary slave serves as D: (ADR-195), DISK2.SH's FAT12 disk.
forever95_build_disk(
    NAME flop
    FAT12
    MANIFEST "${CMAKE_SOURCE_DIR}/tests/disks/flop.txt"
    OUT_VARIABLE flop_disk)
# The scratch disks the VWIN32 probe locked and wrote on Windows 95, by the
# script that made them for that run: q111b is FAT32, q111a FAT16.
set(q111_dir "${CMAKE_BINARY_DIR}/disks/q111")
set(q111_script "${CMAKE_SOURCE_DIR}/w95tests/HOST/DISK111.SH")
add_custom_command(
    OUTPUT "${q111_dir}/Q111B.IMG" "${q111_dir}/Q111A.IMG"
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${q111_dir}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${q111_dir}"
    COMMAND ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV} sh "${q111_script}" "${q111_dir}"
    DEPENDS "${q111_script}"
    COMMENT "Making the VWIN32 probe's scratch disks"
    VERBATIM)
add_custom_target(disk_q111 ALL DEPENDS "${q111_dir}/Q111B.IMG" "${q111_dir}/Q111A.IMG")
set_property(GLOBAL PROPERTY FOREVER95_IDE_DISK_q111b "${q111_dir}/Q111B.IMG")
set_property(GLOBAL PROPERTY FOREVER95_IDE_DISK_q111a "${q111_dir}/Q111A.IMG")
# A disk that held something once and has no partition now: its first 8 MB are
# the bytes a DOS FORMAT leaves, which a new volume must not show.
set(used_image "${CMAKE_BINARY_DIR}/disks/used/C.IMG")
add_custom_command(
    OUTPUT "${used_image}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/disks/used"
    COMMAND ${Python3_EXECUTABLE} -I -c
            "f = open(r'${used_image}', 'wb'); f.write(bytes([0xF6]) * (8 << 20)); f.truncate(131040 * 512)"
    COMMENT "Making a used disk with no partition"
    VERBATIM)
add_custom_target(disk_used ALL DEPENDS "${used_image}")
set_property(GLOBAL PROPERTY FOREVER95_IDE_DISK_used "${used_image}")
# Two disks of 12 MB, each one FAT16 volume from sector 63. small has nothing on
# it, and less room than Setup asks for, though more than FreeDOS and Forever95
# take alone. taken has what Setup knows a Windows 95 by, the file its volume
# starts from, and its folder.
foreach(disk IN ITEMS small taken)
    set(disk_image "${CMAKE_BINARY_DIR}/disks/${disk}/C.IMG")
    set(disk_env ${CMAKE_COMMAND} -E env ${FOREVER95_TOOL_ENV} MTOOLS_SKIP_CHECK=1)
    set(disk_files "")
    if(disk STREQUAL "taken")
        set(disk_files COMMAND ${disk_env} mmd -i "${disk_image}@@32256" ::/WINDOWS
                       COMMAND ${disk_env} mcopy -i "${disk_image}@@32256"
                               "${CMAKE_SOURCE_DIR}/tests/setup/calc_cd.txt" ::/IO.SYS)
    endif()
    add_custom_command(
        OUTPUT "${disk_image}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/disks/${disk}"
        COMMAND ${Python3_EXECUTABLE} -I -c
                "f = open(r'${disk_image}', 'wb'); f.write(bytes(446) + bytes.fromhex('80010100060f3f173f000000415e0000') + bytes(48) + bytes.fromhex('55aa')); f.truncate(24192 * 512)"
        COMMAND ${disk_env} mformat -i "${disk_image}@@32256" -T 24129 -h 16 -s 63 -H 63 -c 2 -r 32
                -N 19970824 ::
        ${disk_files}
        COMMENT "Making the ${disk} disk, one volume of 12 MB"
        VERBATIM)
    add_custom_target(disk_${disk} ALL DEPENDS "${disk_image}")
    set_property(GLOBAL PROPERTY FOREVER95_IDE_DISK_${disk} "${disk_image}")
endforeach()
# Disks with nothing on them, all of each a hole in its file: blank, 130
# cylinders of 16 heads and 63 sectors, which vwin32.disk partitions and
# formats; and blank_big, 520 MiB, large enough for Setup to make it FAT32, and
# a size QEMU's BIOS gives half the heads other BIOSes do (kernel/win32/disk_shape.c).
foreach(blank IN ITEMS blank=131040 blank_big=1064960)
    string(REGEX MATCH "^([^=]*)=(.*)$" matched "${blank}")
    set(blank_name "${CMAKE_MATCH_1}")
    set(blank_sectors "${CMAKE_MATCH_2}")
    set(blank_image "${CMAKE_BINARY_DIR}/disks/${blank_name}/D.IMG")
    add_custom_command(
        OUTPUT "${blank_image}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/disks/${blank_name}"
        COMMAND ${Python3_EXECUTABLE} -I -c
                "open(r'${blank_image}', 'wb').truncate(${blank_sectors} * 512)"
        COMMENT "Making an empty disk of ${blank_sectors} sectors"
        VERBATIM)
    add_custom_target(disk_${blank_name} ALL DEPENDS "${blank_image}")
    set_property(GLOBAL PROPERTY FOREVER95_IDE_DISK_${blank_name} "${blank_image}")
endforeach()
# Both drives of the primary channel, each to a client of its own (ADR-195).
forever95_build_system(
    NAME ata_two
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/ata_two.system"
    COMPONENTS "${ata}" "${ataclient}")
# Drive C: from the boot's disk, and the CD-ROM drive on the secondary channel's master as D:
# (ADR-466).
forever95_build_system(
    NAME c_drive_cd
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/system/c_drive.system"
           "${CMAKE_CURRENT_SOURCE_DIR}/system/cd.system"
    COMPONENTS "${ramdisk}" "${fat}" "${atapi}" "${cdfs}")
# The ATAPI component asked by a client on each drive of the secondary channel (ADR-465).
forever95_build_system(
    NAME atapi_blocks
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/atapi_blocks.system"
    COMPONENTS "${atapi}" "${cdclient}")
# Drive C: with a FAT server a request for \DIE ends, for init's restarts.
forever95_build_system(
    NAME c_drive_dies
    SYSTEM "${CMAKE_CURRENT_SOURCE_DIR}/tests/c_drive_dies.system"
    COMPONENTS "${ramdisk}" "${fat_dies}")
