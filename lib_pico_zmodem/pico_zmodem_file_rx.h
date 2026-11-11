#ifndef ZMODEM_FILE_RECEIVE_H
#define ZMODEM_FILE_RECEIVE_H

#include <stdbool.h>

// Receives files until the sender ends the session. Returns true if every
// file offered was stored complete; false if the session was cancelled,
// timed out, or a file could not be written.

bool zmodem_receive_file(void);

// Used by the ZFILE and ZDATA handlers

void zmodem_receive_progress(void);
void zmodem_receive_error(void);
void zmodem_receive_abort(const char *reason);
void zmodem_receive_cancelled(void);
void zmodem_close_and_remove_partial_file(void);
void zmodem_close_received_file(void);
void zmodem_note_file_failed(void);

void show_rx_bin_payload_buffer(uint buffer_bytes);
void zmodem_show_bin_frame_file_data(void);

#endif
