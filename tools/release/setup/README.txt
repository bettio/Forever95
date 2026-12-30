Forever95's Setup, from main @COMMIT@

Forever95 is an operating system for DOS and classic Windows applications: a
modern reinterpretation of Windows 95, on a simple, modern architecture of its
own.

forever95-setup.iso is the release: Forever95's Setup CD. Everything else in
this folder is for trying it in QEMU.

  run-qemu.sh          a PC with an empty hard disk and the Setup CD in its
                       CD-ROM drive, in QEMU (qemu-system-i386)
  run-kvm.sh           the same PC with KVM, many times faster where the host
                       has it
  machine-empty.img    that PC's hard disk, 512 MB with nothing on it
  machine-freedos.img  another PC's, for --freedos: FreeDOS, its CD driver,
                       nothing of Forever95's
  LICENSE.txt          Forever95's licence, the GNU Lesser General Public
                       License, which the CD has too
  NOTICES.txt          the licences of what others made in Forever95, on the
                       CD as well

Every start is a clean PC. QEMU keeps what the machine writes in a temporary
file it deletes when it quits, so neither disk image ever changes. A restart
inside the machine keeps what it wrote: Setup restarts the PC.

Trying Setup on a PC with nothing on it
  1. ./run-kvm.sh, or ./run-qemu.sh where there is no KVM. The hard disk is
     empty, so the PC starts from the CD.
  2. Setup's wizard comes up. Next, or Enter, goes from page to page: the
     license, the hard disk, FreeDOS's components, Windows' programs. With
     --cd and a Windows 95 CD, one more page has what Setup can take from it,
     all of it checked; Details there chooses single programs, sounds and
     wallpapers.
  3. Setup asks before it formats the disk: Yes, or the Y key. Then it copies
     everything, which takes a few minutes without KVM.
  4. Finish restarts the PC, from its hard disk now: FreeDOS's menu shows for
     five seconds, then Forever95's desktop comes up.

Trying it on a PC that has FreeDOS
  1. ./run-kvm.sh --freedos
  2. At FreeDOS's prompt type d:\setup and press Enter.
  3. Setup's screen: Enter installs. Setup copies Forever95 to C:\WINDOWS,
     keeping in C:\F95OLD what it replaces, and starts it.
  4. Forever95's first start shows Setup's wizard; Next, then Finish, which
     restarts the PC into Forever95's desktop.

As it starts
  The CD's menu waits three seconds for a key and then starts Setup; where the
  hard disk has Forever95 already it waits ten and starts that. While Forever95
  starts, from the CD or from the disk, a small window names the step it is at.
  Esc in it brings Forever95's messages instead. The menu's last line shows
  them from the first one, and on a PC that has Forever95 so does
  C:\WINDOWS\F95 /MESSAGES, typed at FreeDOS's prompt.

DOS commands and batch files
  On a PC that Setup installed, Start > Programs > MS-DOS Prompt opens a window
  for them, and a batch file starts from Start > Run or a folder window. The
  commands are FreeDOS's COMMAND.COM, or Windows 95's where you had Setup take
  that. FreeDOS's games and tools are for FreeDOS's own prompt, which the menu
  offers as the PC starts.

Forever95's own options
  On the PC that Setup installed, C:\WINDOWS\SYSTEM.INI has them in its section
  [Forever95], each with what it does. There is one so far,
  PopfRestoresInterrupts: with 1 a DOS program's interrupts come on again at a
  POPF, as programs written for plain DOS expect; with 0 they stay off in
  32-bit ones, as on Windows 95. A change counts for each DOS program you start
  after it.

INSTALL.TXT on the CD tells the rest, for a real PC too.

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
  reaches what this computer reaches, and nobody reaches the PC. Setup asks
  nothing about it. Once Forever95 is installed it gets an address there as it
  starts, and serial.log says which:
    tcpip: address 10.0.2.15/24 by DHCP, gateway 10.0.2.2, names from 10.0.2.3
  The card is an RTL8139, the one kind Forever95 knows. VirtualBox has none of
  that kind, so there the PC is on no network.
  Programs use it through WSOCK32.DLL, which is Winsock 1.1's, as Windows 95
  has it. Four of our own are in C:\WINDOWS, to try it with from Start > Run:
    ping -t 10.0.2.2           asks this computer, as the PC sees it, for an
                               answer every second, until you close the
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
  From a Windows 95 CD Setup also takes Telnet, FTP and Tracert: they are in the
  System tools of its page for Windows' programs, and start from Start > Run.
  FTP logs in here, but gets no list and no file: for those the other computer
  has to call back, and QEMU's network lets nobody in.
  Where a network gives no address, one is typed in under Network in the
  Control Panel (Start > Settings). It is used at once, and kept.

Options, for both scripts
  --freedos   the PC that has FreeDOS already
  --cd FILE   another CD in the second CD-ROM drive, a Windows 95 one for its
              programs
  --no-network
              leave the network card out of the PC
  --print     print the QEMU command instead of running it
  Any other option goes to QEMU as it is: -full-screen, for one.
  QEMU=PATH runs another qemu-system-i386; MEMORY=MB gives the PC more than
  its 64 MB; SOUND=pipewire, alsa or none for a host without PulseAudio;
  RUN_DIR=PATH keeps serial.log and qmp.sock in that folder, for two
  machines at once.

Going back
  Quitting QEMU throws the run away. Within a run, QEMU's monitor saves and
  restores the whole machine, its memory and its disk: savevm NAME, then loadvm
  NAME as often as you like. Ctrl+Alt+2 shows its window and hides it again; in
  GTK's window it takes the picture's place, and Ctrl+Alt+1 comes back. The
  saved points go when QEMU quits.

When something hangs
  Leave QEMU running. serial.log holds what the machine wrote to its serial
  line, and qmp.sock, QEMU's control socket, lets a debugger look inside the
  running machine.
