Forever95 straight into a program, from main @COMMIT@

Boots Forever95 in QEMU straight into the program you name: no desktop, the
program alone, as Forever95 can also start a machine.

  run-qemu.sh   in QEMU (qemu-system-i386)
  run-kvm.sh    the same with KVM, many times faster where the host has it
  boot/         the kernel and everything a boot needs: the components (disk,
                display, sound, CD-ROM drive, network), INIT, the console
                window, our DLLs, and the hosts of DOS and 16-bit Windows
                programs
  programs/     three programs of ours that use the network
  c.img         a C: with nothing on it but the system sounds, for what the
                program saves during a run
  LICENSE.txt   Forever95's licence, the GNU Lesser General Public License
  NOTICES.txt   the licences of what others made in it

Every start is a clean machine: QEMU keeps what the machine writes in a
temporary file it deletes when it quits, so c.img never changes.

Starting a program
  ./run-kvm.sh FOLDER          the one .EXE or .COM in FOLDER, with its DLLs
  ./run-kvm.sh PROGRAM.EXE     that program alone
  ./run-kvm.sh PROGRAM.EXE X.DLL Y.DLL -- ARGUMENTS
                               with those DLLs, and ARGUMENTS for the program
  ./run-kvm.sh --list          the folders under local/ that hold a program

  A DLL of the program's own takes the place of ours of the same name. Keep
  one folder for each program, and for each version of it: its program and
  the DLLs it loads, each under the name the program asks for. local/ beside
  this file is a place for such folders; releases leave it as it is.

  A program that opens files of its own (help, data) needs them on a drive;
  C: starts with nothing but the system sounds.

As it starts
  A small window names the step Forever95 is at until the program is there.
  Esc in it brings Forever95's messages instead, and --messages shows them
  from the first one.

When the program ends, a box asks whether to start it again or to shut the
machine down; then close QEMU. After --messages the messages' own window asks:
R starts the program again, S shuts down.

The window
  It is SDL's where your QEMU has one, since QEMU's usual one, GTK's, stands
  still while a sound plays: -display gtk brings that one back.
  A click in it gives the machine your mouse and keyboard; Ctrl+Alt+G takes
  them back. In a window you enlarge, or in full screen (Ctrl+Alt+F), a recent
  QEMU loses the mouse's slowest movements: SDL_MOUSE_RELATIVE_SPEED_SCALE=2
  before the command, or as many times as the picture is enlarged, brings them
  back.

The sound
  The machine has a Sound Blaster 16. A program's MIDI files play on the FM
  chip such a card has, which is a device of its own in QEMU, adlib: the
  scripts put it in where your QEMU has it (qemu-system-i386 -device help
  lists it). Without it the machine plays every other sound, and no music of
  that kind.
  A DOS game finds a Sound Blaster at port 220, interrupt 5 or 7, whichever it
  is set to, and DMA channel 1.
  Where its setup asks which card plays its music, choose AdLib or Sound
  Blaster: QEMU has the chip of these two, not the Pro's or the 16's.

The network
  The machine has a network card, on a network that QEMU makes for it alone:
  the machine reaches what this computer reaches, and nobody reaches the
  machine. Forever95 gets an address there as it starts, and serial.log says
  which:
    tcpip: address 10.0.2.15/24 by DHCP, gateway 10.0.2.2, names from 10.0.2.3
  Programs use it through WSOCK32.DLL, which is Winsock 1.1's, as Windows 95
  has it. Four of our own are in programs/, to try it with:
    ./run-kvm.sh programs/WINIPCFG.EXE
                               shows the address and who gave it, gives it back
                               (Release) and asks for one again (Renew)
    ./run-kvm.sh programs/PING.EXE -- -t 10.0.2.2
                               asks this computer, as the machine sees it, for
                               an answer every second, until you close PING's
                               window; a name will do as well.
                               QEMU passes pings on to others only where this
                               computer lets it: on Linux, where the command
                               sysctl net.ipv4.ping_group_range shows a range
                               with one of your groups in it
    ./run-kvm.sh programs/FETCH.EXE -- /w info.cern.ch
                               asks for that web server's page, shows how it
                               begins and waits for Enter
    ./run-kvm.sh --port 2323 programs/ANSWER.EXE
                               waits for calls: nc 127.0.0.1 2323 in a terminal
                               here, or in several; what you type comes back
  A machine without the card has no network, until a program wants to talk to
  another one in the same machine.

Options, for both scripts, before the program
  --cd FILE   a CD in the CD-ROM drive, D:
  --messages  Forever95's messages as it starts, not its small window
  --no-network
              leave the network card out of the machine
  --port PORT this computer, and nobody else, reaches the machine's PORT, at
              127.0.0.1 and the same number
  --setting NAME=VALUE
              one of Forever95's own options, a line in the section [Forever95]
              of SYSTEM.INI; once for each. There is one so far,
              PopfRestoresInterrupts: with 1, as without it, a DOS program's
              interrupts come on again at a POPF, as programs written for plain
              DOS expect; with 0 they stay off in 32-bit ones, as on Windows 95
  --print     print the QEMU command instead of running it
  Any other option goes to QEMU as it is: -full-screen, for one.
  QEMU=PATH runs another qemu-system-i386; MEMORY=MB gives the machine other
  than 256 MB; SOUND=pipewire, alsa or none for a host without PulseAudio;
  RUN_DIR=PATH keeps serial.log and qmp.sock in that folder, for two
  machines at once.

Going back
  Quitting QEMU throws the run away. Within a run, QEMU's monitor saves and
  restores the whole machine: savevm NAME, then loadvm NAME as often as you
  like. Ctrl+Alt+2 shows its window and hides it again; in GTK's window it
  takes the picture's place, and Ctrl+Alt+1 comes back. The saved points go
  when QEMU quits.

When something hangs
  Leave QEMU running. serial.log holds what the machine wrote to its serial
  line, and qmp.sock, QEMU's control socket, lets a debugger look inside the
  running machine.
