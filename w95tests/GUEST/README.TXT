W95T - Windows 95 / Visual C++ 2.0 compatibility test suite
===========================================================

To build and run everything, double-click:

    C:\MAKEALL.BAT

It builds the suite and runs the automatic tests. Press a key at each pause.

Then, for the on-screen window and drawing tests, double-click:

    C:\W95T\RUNVIS.BAT

Follow the instruction boxes: usually just close each window; for the button
tests click the button first; for the message-box test click a button.

When everything has finished, shut Windows 95 down (File, Exit Windows in
Program Manager, or the Start menu) before the disk image is copied back.
RUNVIS.BAT is only needed for the on-screen tests; the probes run in
MAKEALL.BAT.

Individual steps, if you prefer them:

    C:\W95T\BUILDALL.BAT    build only
    C:\W95T\RUNAUTO.BAT     automatic tests only
    C:\W95T\CLEANALL.BAT    delete build output (keeps RESULTS)

Edit C:\W95T\CONFIG.BAT only if Visual C++ 2.0 is not in C:\MSVC20.
