#ifndef ZMODEM_FRAME_RECEIVE_H
#define ZMODEM_FRAME_RECEIVE_H

int wait_for_frame_start_zpad(int timeout_ms);
void zmodem_rx_frame_header(int timeout_ms);

extern zmodem_frame_t receive_frame;

#endif
