Forever95 with Windows' programs preinstalled, from main @COMMIT@

Local only: this machine carries programs of Microsoft's taken from local/.
Never share anything in this folder.

  run-qemu.sh     the machine in QEMU (qemu-system-i386)
  run-kvm.sh      the same with KVM, many times faster where the host has it
  forever95.iso   the CD it starts from: Forever95, its desktop as the shell
  c.img           its C:, 512 MB, with the programs installed in their folders

Every start is a clean machine: QEMU keeps what the machine writes to C: in a
temporary file it deletes when it quits, so c.img never changes. A new release
brings a new C:.

As it starts
  The CD's menu waits three seconds for a key and then starts Forever95. A
  small window names the step it is at until the desktop is there, and again at
  Shut Down. Esc in it brings Forever95's messages instead; the menu's second
  line shows them from the first one.

What is on C:
  What this tree's local/ has of: Calculator, Notepad, Paint, WordPad, Write,
  REGEDIT, TASKMAN, Windows 95's 16-bit games and NT 4.0's Pinball (Start >
  Programs > Accessories), MS-DOS Prompt with Windows 95's COMMAND.COM, EDIT,
  MORE, CHOICE, FIND and SORT, Windows 95's TELNET, FTP, PING and TRACERT
  ("The network", below), its COMCTL32 and MSACM32, Visual C++
  6.0's MFC42 and MSVCRT, which many later programs count on, and installers
  in C:\SETUP; and Forever95's own: Display Properties, the sound scheme, the
  DirectDraw demo (C:\DX), the 16-bit demos (C:\WIN16) and the DOS hello
  programs (C:\DOS).

Forever95's own options
  C:\WINDOWS\SYSTEM.INI has them in its section [Forever95], each with what it
  does. There is one so far, PopfRestoresInterrupts: with 1 a DOS program's
  interrupts come on again at a POPF, as programs written for plain DOS
  expect; with 0 they stay off in 32-bit ones, as on Windows 95. Change it in
  Notepad and save the file. That counts for each DOS program you start after
  it, until you close QEMU: the next start has a new C:, with --d too.

Your own D:
  ./run-kvm.sh --d /path/to/d.qcow2    (a raw disk works too)
  Without --d the machine has no D:.
  D: is kept: install programs there and they stay from run to run, and from
  release to release. When D: holds a FOREVER95 folder, Forever95 keeps the
  registry in it, so what installers set there stays too; and the shell
  starts what the registry's Run keys name as it comes up, so a batch file
  on D: can put back what an installer left in C:\WINDOWS\SYSTEM. End with
  Start > Shut Down before you close QEMU, so that everything written reaches
  the disk. To keep a state of D: you can go
  back to, with QEMU closed:
    qemu-img snapshot -c NAME d.qcow2     saves it
    qemu-img snapshot -a NAME d.qcow2     goes back to it
    qemu-img snapshot -l d.qcow2          lists them
  QEMU lets one machine at a time use a disk.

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
  has it. Some to try it with are in C:\WINDOWS. Windows 95's own, where this
  tree's local/ has them, from Start > Run or an MS-DOS Prompt:
    telnet HOST                works on another computer, at its own prompt.
                               With 10.0.2.2 for HOST it is this one; another
                               port goes in the Connect box, by its number
    ftp HOST                   copies files: a name and a password, then dir,
                               get FILE, put FILE and quit. Here only the first
                               two work: for each list and each file the other
                               computer has to call back, and QEMU's network
                               lets nobody in
    tracert HOST               shows the way there, in an MS-DOS Prompt: here
                               its end alone, as QEMU's network hides the rest
    ping -t 10.0.2.2           asks this computer, as the machine sees it, for
                               an answer every second, until you close the
                               window; a name will do as well.
                               QEMU passes pings on to others only where this
                               computer lets it: on Linux, where the command
                               sysctl net.ipv4.ping_group_range shows a range
                               with one of your groups in it
  And our own:
    winipcfg                   shows the address and who gave it, gives it back
                               (Release) and asks for one again (Renew)
    fetch /w info.cern.ch      asks for that web server's page, shows how it
                               begins and waits for Enter
    answer                     waits for calls, which only programs in this
                               machine can make: fetch /w 127.0.0.1:2323 is one
  Where a network gives no address, one is typed in under Network in the
  Control Panel (Start > Settings). It is used at once, and kept.

Options, for both scripts
  --d FILE    your own disk as D:
  --cd FILE   a CD in the second CD-ROM drive, F: (the machine's CD is E:)
  --no-network
              leave the network card out of the machine
  --print     print the QEMU command instead of running it
  Any other option goes to QEMU as it is: -full-screen, for one.
  QEMU=PATH runs another qemu-system-i386; MEMORY=MB gives the machine other
  than 256 MB; SOUND=pipewire, alsa or none for a host without PulseAudio;
  RUN_DIR=PATH keeps serial.log and qmp.sock in that folder, for two
  machines at once.

Going back
  Quitting QEMU throws C:'s changes away. Within a run, QEMU's monitor saves
  and restores the whole machine: savevm NAME, then loadvm NAME. Ctrl+Alt+2
  shows its window and hides it again; in GTK's window it takes the picture's
  place, and Ctrl+Alt+1 comes back. With --d the saved points are kept in your
  D: until you delete them (qemu-img snapshot -d NAME), and D: has to be a
  .qcow2: a raw disk cannot hold them.

When something hangs
  Leave QEMU running. serial.log holds what the machine wrote to its serial
  line, and qmp.sock, QEMU's control socket, lets a debugger look inside the
  running machine.
