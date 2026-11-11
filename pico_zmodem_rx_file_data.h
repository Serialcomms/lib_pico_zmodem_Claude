#ifndef ZMODEM_FILE_DATA_RECEIVE_H
#define ZMODEM_FILE_DATA_RECEIVE_H

#include <stdbool.h>

void frame_z_file_data(void);
bool zmodem_write_payload_to_pico_flash(void);

#endif
