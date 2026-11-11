#ifndef ZMODEM_FILE_TRANSMIT_H
#define ZMODEM_FILE_TRANSMIT_H

void zmodem_send_file(int argc, void *argv[]);

void zmodem_send_file_data();

void zmodem_send_full_payload();

void zmodem_send_part_payload();

void zmodem_send_wait_payload();

void zmodem_send_last_payload();

void zmodem_send_file_complete();

void zmodem_send_zfile_header();

void zmodem_send_next_file();

void zmodem_send_end_of_file();

void zmodem_send_finish_session();

// void zmodem_prepare_transfer_summary(int argc, void *argv[]);

void zmodem_prepare_transfer_summary(void *argv[]);

void zmodem_start_send_loop(void *argv[]);

//void zmodem_start_send_loop(size_t file_count, void *argv[]);


//void zmodem_start_send_file(char *file_name);

//void zmodem_send_files_by_name(int argc, void *argv[]);

void zmodem_wait_for_zpos_header();

void zmodem_prepare_file_info_subpacket();

void zmodem_initiate_receiver();

void zmodem_get_receiver_settings();

void zmodem_get_receiver_capabilities();

void zmodem_send_zfile_header_and_wait_for_response();

#endif