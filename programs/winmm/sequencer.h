/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef FOREVER95_WINMM_SEQUENCER_H
#define FOREVER95_WINMM_SEQUENCER_H

/* MCI's numbers, as Windows 95's MMSYSTEM.H has them, and the sequencer behind them (ADR-731). */

#include "winmm.h"

#define MCI_OPEN 0x0803U
#define MCI_CLOSE 0x0804U
#define MCI_PLAY 0x0806U
#define MCI_SEEK 0x0807U
#define MCI_STOP 0x0808U
#define MCI_PAUSE 0x0809U
#define MCI_INFO 0x080AU
#define MCI_GETDEVCAPS 0x080BU
#define MCI_SET 0x080DU
#define MCI_SAVE 0x0813U
#define MCI_STATUS 0x0814U
#define MCI_LOAD 0x0850U
#define MCI_COPY 0x0852U
#define MCI_PASTE 0x0853U
#define MCI_RESUME 0x0855U
#define MCI_DELETE 0x0856U

#define MCI_NOTIFY 0x00000001UL
#define MCI_WAIT 0x00000002UL
#define MCI_FROM 0x00000004UL
#define MCI_TO 0x00000008UL
#define MCI_TRACK 0x00000010UL

#define MCI_NOTIFY_SUCCESSFUL 1U
#define MCI_NOTIFY_SUPERSEDED 2U
#define MCI_NOTIFY_ABORTED 4U

#define MCIERR_INVALID_DEVICE_ID 257U
#define MCIERR_UNRECOGNIZED_KEYWORD 259U
#define MCIERR_UNRECOGNIZED_COMMAND 261U
#define MCIERR_INVALID_DEVICE_NAME 263U
#define MCIERR_OUT_OF_MEMORY 264U
#define MCIERR_DEVICE_OPEN 265U
#define MCIERR_PARAM_OVERFLOW 268U
#define MCIERR_MISSING_PARAMETER 273U
#define MCIERR_UNSUPPORTED_FUNCTION 274U
#define MCIERR_FILE_NOT_FOUND 275U
#define MCIERR_CANNOT_USE_ALL 279U
#define MCIERR_MULTIPLE 280U
#define MCIERR_OUTOFRANGE 282U
#define MCIERR_FLAGS_NOT_COMPATIBLE 284U
#define MCIERR_DUPLICATE_ALIAS 289U
#define MCIERR_BAD_TIME_FORMAT 293U
#define MCIERR_DUPLICATE_FLAGS 295U
#define MCIERR_INVALID_FILE 296U
#define MCIERR_NULL_PARAMETER_BLOCK 297U
#define MCIERR_NONAPPLICABLE_FUNCTION 302U
#define MCIERR_FILENAME_REQUIRED 304U
#define MCIERR_DEVICE_NOT_INSTALLED 306U
#define MCIERR_SEQ_DIV_INCOMPATIBLE 336U
#define MCIERR_SEQ_PORT_INUSE 337U
#define MCIERR_SEQ_PORT_NONEXISTENT 338U

#define MCI_DEVTYPE_SEQUENCER 523U

typedef struct Sequencer Sequencer;

/* A sequencer over @p file, or over none; 0 or the error. */
DWORD sequencer_open(Sequencer **made, char *file);

/* Any command but the open and the close, for the device whose number is @p id. */
DWORD sequencer_command(Sequencer *sequencer, UINT id, UINT message, DWORD flags, DWORD parameter);

/* Stop it, the notice of a play cut short with it, and give everything back. */
void sequencer_close(Sequencer *sequencer);

/* Post MM_MCINOTIFY for device @p id to a window, or to nobody. */
void sequencer_tell(HWND window, UINT id, WPARAM how);

/* A text in memory of its own; NULL without memory. */
char *sequencer_copy(const char *text);

#endif /* FOREVER95_WINMM_SEQUENCER_H */
