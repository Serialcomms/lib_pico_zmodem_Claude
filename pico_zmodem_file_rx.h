#ifndef ZMODEM_FILE_RECEIVE_H
#define ZMODEM_FILE_RECEIVE_H

void zmodem_receive_file();

void zmodem_receive_complete();

void frame_z_timeout();

void frame_z_request_init();

void frame_z_file_data();

void frame_z_unknown();

void frame_z_file_end();

void frame_z_finish();

void show_rx_bin_payload_buffer(uint buffer_bytes);
void zmodem_show_bin_frame_file_data();

//extern zmodem_file_t receive_file;

#endif
