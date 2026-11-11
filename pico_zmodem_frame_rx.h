#ifndef ZMODEM_FRAME_RECEIVE_H
#define ZMODEM_FRAME_RECEIVE_H

#include <stdint.h>

int wait_for_frame_start_zpad(int timeout_ms);
void zmodem_rx_frame_header(int timeout_ms);
void zmodem_rx_frame_header_after_zpad(void);
void zmodem_store_frame_header(const uint8_t header[5]);

extern zmodem_frame_t receive_frame;

#endif
