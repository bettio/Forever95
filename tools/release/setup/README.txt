Forever95's Setup, from master @COMMIT@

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
  NOTICES.txt          the licences of what others made in Forever95, which
                       the CD has too

Every start is a clean PC. QEMU keeps what the machine writes in a temporary
file it deletes when it quits, so neither disk image ever changes. A restart
inside the machine keeps what it wrote: Setup restarts the PC.

Trying Setup on a PC with nothing on it
  1. ./run-kvm.sh, or ./run-qemu.sh where there is no KVM. The hard disk is
     empty, so the PC starts from the CD.
  2. Setup's wizard comes up. Next, or Enter, goes from page to page: the hard
     disk, FreeDOS's components, Windows' programs. With --cd and a Windows 95
     CD, one more page has what Setup can take from it, all of it checked;
     Details there chooses single programs, sounds and wallpapers.
  3. Setup asks before it formats the disk: Yes, or the Y key. Then it copies
     everything, which takes a few minutes without KVM.
  4. Finish restarts the PC, from its hard disk now: FreeDOS's menu shows for
     five seconds, then Forever95's desktop comes up.

Trying it on a PC that has FreeDOS
  1. ./run-kvm.sh --freedos
  2. At FreeDOS's prompt type d:\setup and press Enter.
  3. Setup's screen: Enter installs. Setup copies Forever95 to C:\WINDOWS,
     keeping in C:\F95OLD what it replaces, and restarts the PC into it.
  4. Forever95's first start shows Setup's wizard; Next, then Finish, which
     restarts the PC into Forever95's desktop.

INSTALL.TXT on the CD tells the rest, for a real PC too.

Options, for both scripts
  --freedos   the PC that has FreeDOS already
  --cd FILE   another CD in the second CD-ROM drive, a Windows 95 one for its
              programs
  --print     print the QEMU command instead of running it
  Any other option goes to QEMU as it is: -display sdl, for one.
  QEMU=PATH runs another qemu-system-i386; MEMORY=MB gives the PC more than
  its 64 MB; SOUND=pipewire, alsa or none for a host without PulseAudio (the
  PC has a Sound Blaster 16); RUN_DIR=PATH keeps serial.log and qmp.sock in
  that folder, for two machines at once.

Going back
  Quitting QEMU throws the run away. Within a run, QEMU's monitor (Ctrl+Alt+2
  in its window, Ctrl+Alt+1 to come back) saves and restores the whole
  machine, its memory and its disk: savevm NAME, then loadvm NAME as often as
  you like. The saved points go when QEMU quits.

When something hangs
  Leave QEMU running. serial.log holds what the machine wrote to its serial
  line, and qmp.sock, QEMU's control socket, lets a debugger look inside the
  running machine.
