#ifndef ZMODEM_FILE_TRANSMIT_H
#define ZMODEM_FILE_TRANSMIT_H

#include <stdbool.h>

// Sends the named files. Returns true if the receiver acknowledged every
// file; false if a file could not be read, was refused, or the session
// was cancelled or timed out.

bool zmodem_send_file(int argc, void *argv[]);

#endif
