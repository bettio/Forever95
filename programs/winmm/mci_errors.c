/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#include "winmm.h"

#define FIRST_TEXT 257U

/*
 * MCI's errors in Windows 95's own words, slips included: a program may show
 * them or look for them. A number between two of them has none.
 */
/* clang-format off: one number to an entry */
static const char *const texts[] = {
    [257 - FIRST_TEXT] = "Invalid MCI device ID. Use the ID returned when opening the MCI device.",
    [259 - FIRST_TEXT] = "The command parameter used is not defined in the MCI command set.",
    [261 - FIRST_TEXT] = "The command used is not a valid MCI command.",
    [262 - FIRST_TEXT] =
        "There is a problem with your media device. Make sure it is working properly or contact "
        "the device manufacturer.",
    [263 - FIRST_TEXT] = "This is not a registered MCI device.",
    [264 - FIRST_TEXT] =
        "There is not enough memory available for this task. Quit one or more programs, and then "
        "try again.",
    [265 - FIRST_TEXT] =
        "This alias is already in use by this program. Use a unique alias rather than the device "
        "name.",
    [266 - FIRST_TEXT] =
        "The device could not be loaded. Verify that the driver is installed correctly.",
    [267 - FIRST_TEXT] = "The command string is empty.",
    [268 - FIRST_TEXT] =
        "The output string was too large to fit in the return buffer. Increase the size of the "
        "buffer.",
    [269 - FIRST_TEXT] =
        "The specified command requires a character-string parameter. Please provide one.",
    [270 - FIRST_TEXT] = "The integer entered is invalid for this command. Please enter a number.",
    [271 - FIRST_TEXT] =
        "The device driver returned an invalid return type. To obtain a new driver, contact the "
        "device manufacturer.",
    [272 - FIRST_TEXT] =
        "There is a problem with the device driver. Check with the device manufacturer about "
        "obtaining a new driver.",
    [273 - FIRST_TEXT] = "The specified command is missing a paramter. Please enter one.",
    [274 - FIRST_TEXT] = "The MCI device you are using does not support the specified command.",
    [275 - FIRST_TEXT] =
        "Cannot find the specified file. Make sure the path and filename are correct.",
    [276 - FIRST_TEXT] = "The device driver is not ready. Wait a minute and try again.",
    [277 - FIRST_TEXT] = "A problem occurred in initializing MCI. Try restarting Windows.",
    [278 - FIRST_TEXT] =
        "This is a driver specific error and the driver is closed. Try the command again.",
    [279 - FIRST_TEXT] = "Use a specific device name for this command.",
    [280 - FIRST_TEXT] =
        "Errors occurred in more than one device. Specify each command and device separately to "
        "determine which devices caused the errors.",
    [281 - FIRST_TEXT] =
        "This file could not be played. Check the filename or install a driver that supports "
        "this type of file.",
    [282 - FIRST_TEXT] = "The parameter is out of range for the specified command.",
    [284 - FIRST_TEXT] = "The specified parameters cannot be used together.",
    [286 - FIRST_TEXT] =
        "Cannot save the specified file. Make sure you have enough disk space or are still "
        "connected to the network.",
    [287 - FIRST_TEXT] =
        "Cannot find the specified device. Make sure it is installed or that the device name is "
        "spelled correctly.",
    [288 - FIRST_TEXT] =
        "The specified device is now being closed. Wait a few seconds, and then try again.",
    [289 - FIRST_TEXT] =
        "The specified alias is already being used in this application. Use a unique alias.",
    [290 - FIRST_TEXT] = "The constant used is invalid for this command.",
    [291 - FIRST_TEXT] =
        "The device driver is already in use. To share it, use the 'shareable' parameter with "
        "each 'open' command.",
    [292 - FIRST_TEXT] =
        "The specified command requires an alias, file, driver, or device name. Please supply "
        "one.",
    [293 - FIRST_TEXT] =
        "The specified value for the time format is invalid. Refer to the MCI documentation for "
        "valid formats.",
    [294 - FIRST_TEXT] =
        "A closing double-quotation mark is missing from the parameter value. Please supply one.",
    [295 - FIRST_TEXT] = "A parameter or value was specified twice. Only specify it once.",
    [296 - FIRST_TEXT] =
        "The file cannot be played on the specified MCI device. The file may be corrupt, or not "
        "in the correct format.",
    [297 - FIRST_TEXT] = "A null parameter block was passed to MCI.",
    [298 - FIRST_TEXT] = "Cannot save an unnamed file. Supply a filename.",
    [299 - FIRST_TEXT] = "You must specify an alias when using the 'new' parameter.",
    [300 - FIRST_TEXT] = "Cannot use the 'notify' flag with auto-opened devices.",
    [301 - FIRST_TEXT] = "Cannot use a filename with the specified device.",
    [302 - FIRST_TEXT] =
        "Cannot carry out the commands in the order specified. Correct the command sequence, and "
        "then try again.",
    [303 - FIRST_TEXT] =
        "Cannot carry out this command on an auto-opened device. Wait until the device is "
        "closed, and then try again.",
    [304 - FIRST_TEXT] = "The filename is invalid.",
    [305 - FIRST_TEXT] =
        "Cannot specify extra characters after a string enclosed in quotation marks.",
    [306 - FIRST_TEXT] =
        "This device is not installed. To install a new driver, double-click the Add New "
        "Hardware icon in Control Panel.",
    [307 - FIRST_TEXT] =
        "Cannot access the specified file or MCI device. Try changing directories or restarting "
        "your computer.",
    [308 - FIRST_TEXT] =
        "Cannot access the specified file or MCI device because the application cannot change "
        "directories.",
    [309 - FIRST_TEXT] =
        "Cannot access specified file or MCI device because the application cannot change drives.",
    [310 - FIRST_TEXT] = "Specify a device or driver name that is less than 79 characters.",
    [311 - FIRST_TEXT] = "Specify a device or driver name that is less than 69 characters.",
    [312 - FIRST_TEXT] =
        "The specified command requires a numeric parameter. For example, 'play to 10'. Please "
        "provide one.",
    [320 - FIRST_TEXT] =
        "All wave devices that can play files in this format are in use. Try again when a wave "
        "device is free.",
    [321 - FIRST_TEXT] =
        "The current wave device is in use. Wait until the device is free, and then try again.",
    [322 - FIRST_TEXT] =
        "All wave devices that can record files in this format are in use. Try again when a wave "
        "device is free.",
    [323 - FIRST_TEXT] =
        "The current wave device is in use. Wait until the device is free, and then try again.",
    [324 - FIRST_TEXT] = "The playback device is in use. Wait until it is finished, and try again.",
    [325 - FIRST_TEXT] =
        "The recording device is in use. Wait until it is finished, and try again.",
    [326 - FIRST_TEXT] = "No wave device that can play files in the current format is installed.",
    [327 - FIRST_TEXT] =
        "This device cannot recognize the current file format. Select a different device, and "
        "then try again.",
    [328 - FIRST_TEXT] = "No wave device that can record files in the current format is installed.",
    [329 - FIRST_TEXT] =
        "This device cannot recognize the current file format. Select a different device, and "
        "then try again.",
    [336 - FIRST_TEXT] =
        "Cannot use the song-pointer time format and the SMPTE time-format together.",
    [337 - FIRST_TEXT] =
        "The specified MIDI device is already in use. Wait until it is free, and then try again.",
    [338 - FIRST_TEXT] =
        "This device is not installed. To install a new driver, double- click the Add New "
        "Hardware icon in Control Panel.",
    [346 - FIRST_TEXT] = "There is no display window.",
    [347 - FIRST_TEXT] = "Could not create or use window.",
    [348 - FIRST_TEXT] =
        "Cannot read this file. Make sure the file hasn't been deleted, or check your disk or "
        "network connection.",
    [349 - FIRST_TEXT] =
        "Cannot write to the specified file. Make sure you have enough disk space or are still "
        "connected to the network.",
    [350 - FIRST_TEXT] = "This CD disc does not contain a universal product code.",
};
/* clang-format on */

/*
 * The error is the low word; a driver's own device number may be above it.
 * PROVISIONAL, as no probe has asked: a number with no words answers FALSE and
 * an empty text, a text too long is cut to fit, and no room at all is FALSE.
 */
BOOL WINAPI mciGetErrorStringA(DWORD error, char *text, UINT size)
{
    UINT number = error & 0xFFFFU;
    const char *words = "";
    UINT at = 0;

    if (size == 0 || IsBadWritePtr(text, size)) {
        return FALSE;
    }
    if (number >= FIRST_TEXT && number - FIRST_TEXT < sizeof(texts) / sizeof(texts[0]) &&
        texts[number - FIRST_TEXT] != 0) {
        words = texts[number - FIRST_TEXT];
    }
    while (at + 1 < size && words[at] != '\0') {
        text[at] = words[at];
        at++;
    }
    text[at] = '\0';

    return words[0] != '\0';
}
