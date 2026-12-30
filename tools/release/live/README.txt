Forever95's live CD, from main @COMMIT@

Forever95 is an operating system for DOS and classic Windows applications: a
modern reinterpretation of Windows 95, on a simple, modern architecture of its
own.

forever95-live.iso is the release: Forever95 started from its own CD, with
only Forever95's own programs, its C: in memory. Everything else in this
folder is for trying it in QEMU.

  run-qemu.sh   a PC with no hard disk that boots the CD, in QEMU
                (qemu-system-i386)
  run-kvm.sh    the same PC with KVM, many times faster where the host has it
  LICENSE.txt   Forever95's licence, the GNU Lesser General Public License, which
                the CD has too
  NOTICES.txt   the licences of what others made in it, on the CD as well

As it starts
  The CD's menu waits three seconds for a key and then starts Forever95. A
  small window names the step it is at until the desktop is there, and again at
  Shut Down. Esc in it brings Forever95's messages instead; the menu's second
  line shows them from the first one.

What is on it
  The desktop, its folder windows, the Start menu and the taskbar; Display
  Properties (Start > Settings > Control Panel); the system sounds; and, from
  Start > Run: c:\dx\flipdemo.exe (a DirectDraw demo: Esc ends it),
  c:\win16\demo.exe and c:\win16\hello.exe (16-bit Windows programs),
  c:\win16\faults.exe (16-bit faults and their boxes), c:\dos\hello.com (a
  DOS program in its window). C:\WINDOWS\SYSTEM holds Forever95's own DLLs,
  for a program brought on another CD (--cd).

DOS commands and batch files
  Start > Programs > MS-DOS Prompt opens a window for them; exit closes it. A
  batch file starts from Start > Run or a folder window as well. The commands
  are FreeDOS's COMMAND.COM, FreeCOM 0.86a, which is free software under the
  GNU General Public License: its package, sources and all, is on the CD as
  FREECOM.ZIP. None of FreeDOS's other programs are here; Forever95's Setup CD
  has them.

Forever95's own options
  There is one so far, PopfRestoresInterrupts. A DOS program's interrupts come
  on again at a POPF, as programs written for plain DOS expect; on Windows 95
  they stay off in 32-bit ones. To have that here, type at the MS-DOS Prompt:
    echo [Forever95]>>c:\windows\system.ini
    echo PopfRestoresInterrupts=0>>c:\windows\system.ini
  It counts for each DOS program you start after it, until the machine stops.

C: is in memory: everything written goes when the machine stops. Shut Down
ends the session.

The window
  It is SDL's where your QEMU has one, since QEMU's usual one, GTK's, stands
  still while a sound plays: -display gtk brings that one back.
  A click in it gives the PC your mouse and keyboard; Ctrl+Alt+G takes
  them back. In a window you enlarge, or in full screen (Ctrl+Alt+F), a recent
  QEMU loses the mouse's slowest movements: SDL_MOUSE_RELATIVE_SPEED_SCALE=2
  before the command, or as many times as the picture is enlarged, brings them
  back.

The sound
  The PC has a Sound Blaster 16. A program's MIDI files play on the FM chip
  such a card has, which is a device of its own in QEMU, adlib: the scripts
  put it in where your QEMU has it (qemu-system-i386 -device help lists it).
  Without it the PC plays every other sound, and no music of that kind.
  A DOS game finds a Sound Blaster at port 220, interrupt 5 or 7, whichever it
  is set to, and DMA channel 1.
  Where its setup asks which card plays its music, choose AdLib or Sound
  Blaster: QEMU has the chip of these two, not the Pro's or the 16's.

The network
  The PC has a network card, on a network that QEMU makes for it alone: the PC
  reaches what this computer reaches, and nobody reaches the PC. Forever95 gets
  an address there as it starts, and serial.log says which:
    tcpip: address 10.0.2.15/24 by DHCP, gateway 10.0.2.2, names from 10.0.2.3
  The card is an RTL8139, the one kind Forever95 knows. VirtualBox has none of
  that kind, so there the PC is on no network.
  Programs use it through WSOCK32.DLL, which is Winsock 1.1's, as Windows 95
  has it. Four of our own are in C:\WINDOWS, to try it with from Start > Run:
    ping -t 10.0.2.2           asks this computer, as the PC sees it, for
                               an answer every second, until you close the
                               window; a name will do as well.
                               QEMU passes pings on to others only where this
                               computer lets it: on Linux, where the command
                               sysctl net.ipv4.ping_group_range shows a range
                               with one of your groups in it
    fetch /w info.cern.ch      asks for that web server's page, shows how it
                               begins and waits for Enter
    winipcfg                   shows the address and who gave it, gives it back
                               (Release) and asks for one again (Renew)
    answer                     waits for calls, which only programs in this
                               PC can make: fetch /w 127.0.0.1:2323 is one
  Where a network gives no address, one is typed in under Network in the
  Control Panel (Start > Settings). It is used at once, and kept.

Options, for both scripts
  --cd FILE   another CD in the second CD-ROM drive, E: (the live CD is D:)
  --no-network
              leave the network card out of the PC
  --print     print the QEMU command instead of running it
  Any other option goes to QEMU as it is: -full-screen, for one.
  QEMU=PATH runs another qemu-system-i386; MEMORY=MB gives the PC other than
  256 MB; SOUND=pipewire, alsa or none for a host without PulseAudio;
  RUN_DIR=PATH keeps serial.log and qmp.sock in that folder, for two
  machines at once.

Going back
  Within a run, QEMU's monitor saves and restores the whole machine: savevm
  NAME, then loadvm NAME as often as you like. Ctrl+Alt+2 shows its window and
  hides it again; in GTK's window it takes the picture's place, and Ctrl+Alt+1
  comes back. The saved points go when QEMU quits.

When something hangs
  Leave QEMU running. serial.log holds what the machine wrote to its serial
  line, and qmp.sock, QEMU's control socket, lets a debugger look inside the
  running machine.
