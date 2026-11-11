#include "stdio.h"
#include "errno.h"
#include <sys/stat.h>
#include "pico/stdlib.h"
#include "pico/printf.h"
#include "pico/status_led.h"
#include "string.h"

//#include "spiffs_directory.h"

#include "pico_dma_printf.h"

#include "pico_zmodem_base.h"
#include "pico_zmodem_file_tx.h"
#include "pico_zmodem_file_rx.h"
#include "pico_zmodem_frame_rx.h"
#include "pico_zmodem_rx_file_info.h"
#include "pico_zmodem_rx_hex_frame.h"
#include "pico_zmodem_tx_hex_frame.h"
#include "pico_zmodem_rx_bin_frame.h"
#include "pico_zmodem_rx_zdle_values.h"

zmodem_file_t send_file;

extern zmodem_subpacket_t send_subpacket;

extern zmodem_subpacket_t receive_subpacket;

extern zmodem_frame_t send_frame;

extern zmodem_frame_t receive_frame;

extern void zmodem_send_subpacket(bool send_crc32);

//extern void dma_printf(const char *format, ...);

extern char get_printing_ascii_char(char test_char);

zmodem_transfer_peer_t zmodem_sender;
zmodem_transfer_peer_t zmodem_receiver;

void zmodem_send_file(int argc, void *argv[]) {

  if (argc == 0) {

    printf("\r\n");

    printf("usage: sz file1.txt file2.txt file3.txt \r\n");

  } else {

    zmodem_initiate_receiver();

    if (zmodem_sender.peer_initialised == true) {

        zmodem_sender.total_file_count = argc;

        zmodem_prepare_transfer_summary(argv);

        zmodem_start_send_loop(argv);

        zmodem_send_finish_session();

    } else {

        printf("Zmodem send %i files, failed to initiate receiver\r\n", argc);

    };

  }

  busy_wait_ms(125);  // prevent truncation of session complete message

  printf("zmodem session complete\r\n");
 

}

void zmodem_prepare_transfer_summary(void *argv[]) {

    size_t file_number = 0;

    zmodem_sender.send_file_number = 0;

    dma_printf("preparing initial transfer summary, file count = %i\r\n", zmodem_sender.total_file_count);
   
    while (zmodem_sender.total_file_count > file_number) {

        zmodem_sender.current_file = fopen(argv[file_number], "r");

        dma_printf("zmodem transfer summary, file %i name = %s\r\n", 
           file_number, argv[file_number]);

        if (zmodem_sender.current_file != NULL) {

            zmodem_sender.files_remaining += 1;

            fseek(zmodem_sender.current_file, 0L, SEEK_END);

            zmodem_sender.total_byte_count += ftell(zmodem_sender.current_file);

            fseek(zmodem_sender.current_file, 0L, SEEK_SET);

            fclose(zmodem_sender.current_file);

            file_number += 1;

        } else {

            busy_wait_ms(333);

            file_number += 1;

            dma_printf("zmodem transfer summary, error %d opening file %i name = %s\r\n", 
                errno, file_number, argv[file_number]);

        }       

    }  

    dma_printf("Preparing to send %d files, total bytes = %d\r\n", file_number, zmodem_sender.total_byte_count);
}

void zmodem_update_transfer_summary(void *argv[]) {

    zmodem_sender.current_file = fopen(argv[zmodem_sender.send_file_number], "r");

    if (zmodem_sender.current_file != NULL) {

        zmodem_sender.files_remaining -= 1;

        fseek(zmodem_sender.current_file, 0L, SEEK_SET);

        fclose(zmodem_sender.current_file);

        // file_number += 1;

    } else {

       // dma_printf("zmodem transfer summary, error opening file %i name = %s\r\n", file_number, argv[file_number]);

    }   

}

void zmodem_start_send_loop(void *file_name[]) {

    zmodem_sender.send_file_number = 0;
    zmodem_sender.total_byte_count = 0;

    dma_printf("Zmodem send %i file(s), receiver initialised\r\n", zmodem_sender.files_remaining);

    while (zmodem_sender.files_remaining > 0) {

        strcpy(send_file.pico_file_name, file_name[zmodem_sender.send_file_number]);

        zmodem_prepare_file_info_subpacket();

        zmodem_send_zfile_header();

        zmodem_wait_for_zpos_header();

        zmodem_send_next_file();

        zmodem_send_end_of_file();

        zmodem_sender.send_file_number += 1;

        zmodem_sender.files_remaining -= 1;

        zmodem_sender.total_byte_count -= send_file.pico_file_size;

    }

}

void zmodem_send_next_file() {

    char printf_result[14U];

    send_file.pico_file = fopen(send_file.pico_file_name, "r");

    if (send_file.pico_file == NULL) {

        printf("error opening file %s\r\n", send_file.pico_file_name);

    } else {

        fseek(send_file.pico_file, 0L, SEEK_END);

        send_file.pico_file_size = ftell(send_file.pico_file);

        fseek(send_file.pico_file, 0L, SEEK_SET);

        //spiffs_snprintf_uint_commas(send_file.pico_file_size, printf_result);

        printf("zmodem opened file %s, size = %s\r\n", send_file.pico_file_name, printf_result);

        zmodem_send_file_data();
       
        fclose(send_file.pico_file);
    }
}

void zmodem_initiate_receiver() {

    bool receiver_wait;

    zmodem_sender.peer_initialised = false;

    absolute_time_t receiver_timeout = make_timeout_time_ms(20 * 1000);
       
    do {

        zmodem_rx_frame_header(1000); 
    
        receiver_wait = !time_reached(receiver_timeout);

        char *frame_type = get_zmodem_frame_short_text_from_value(receive_frame.frame_type_number);

        dma_printf("zfile initial response from receiver = %s (Z_RINIT expected) \r\n", frame_type);

    } while (receive_frame.frame_type_number != Z_RINIT && receiver_wait == true);

    if (receive_frame.frame_type_number == Z_RINIT) {

        dma_printf("Zmodem receiver initial Z_RINIT response received\r\n");

        zmodem_get_receiver_capabilities();

        zmodem_sender.peer_initialised = true;
     
    } else {

        char *frame_type = get_zmodem_frame_short_text_from_value(receive_frame.frame_type_number);

        printf("Zmodem receiver invalid response %s received or receiver timeout\r\n", frame_type);

    }
}

void zmodem_get_receiver_capabilities() {

    uint8_t Z_F1 = receive_frame.frame_header_flags[1] & ZF1_ZMMASK;

    zmodem_receiver.zf1_options.skip_if_file_not_present_at_rx          = Z_F1 & ZF1_ZMSKNOLOC;

    zmodem_receiver.zf1_options.transfer_if_source_newer_or_longer      = Z_F1 & ZF1_ZMNEWL;

    zmodem_receiver.zf1_options.transfer_if_crc_or_length_unequal       = Z_F1 & ZF1_ZMCRC;

    zmodem_receiver.zf1_options.append_to_existing_file                 = Z_F1 & ZF1_ZMAPND;

    zmodem_receiver.zf1_options.replace_existing_file                   = Z_F1 & ZF1_ZMCLOB;
    
    zmodem_receiver.zf1_options.transfer_if_source_newer_or_longer      = Z_F1 & ZF1_ZMNEW;
    
    zmodem_receiver.zf1_options.transfer_if_dates_or_lengths_unequal    = Z_F1 & ZF1_ZMDIFF;

    zmodem_receiver.zf1_options.protect_existing_destination_file       = Z_F1 & ZF1_ZMPROT;

    zmodem_receiver.zf1_options.change_filename_if_destination_exists   = Z_F1 & ZF1_ZMCHNG;

}

void zmodem_prepare_file_info_subpacket() {

    dma_printf("zmodem preparing file info header, file name = %s, %i bytes\r\n", 
        send_file.pico_file_name, send_file.pico_file_size);

    send_subpacket.type_number = Z_CRCW;

    char *payload_name = &send_subpacket.payload_bytes[0];

    size_t payload_size = sizeof(send_subpacket.payload_bytes);

    memset(payload_name, 0x00, payload_size);

    strcpy(payload_name, send_file.pico_file_name);

    size_t name_size = strlen(send_file.pico_file_name);

    char *payload_info = &send_subpacket.payload_bytes[name_size + 1];

    unsigned long MODTIME = 1767225600; // 1st January 2026 00:00:00
    unsigned int FILEMODE = 0100644;    // Permissions -rw-r--r--
    unsigned long FILESIZE = send_file.pico_file_size;

    size_t info_size = snprintf(payload_info, payload_size,

        "%lu %lo %o 0 %u %lu",

        FILESIZE,
        MODTIME,   
        FILEMODE,
        zmodem_sender.files_remaining,
        zmodem_sender.total_byte_count
        //FILESIZE

    );

    send_subpacket.payload_size = name_size + 1 + info_size + 1;

    dma_printf("zmodem prepare info header, name size = %i, info size = %i, subpacket length = %i\r\n", 
        name_size, info_size, send_subpacket.payload_size);

}

void zmodem_send_zfile_header() {

    send_subpacket.type_number = Z_CRCW;

    transmit_zfile_header(ZF0_ZCBIN, ZF1_ZMCLOB, ZF2_ZTNOR, 0);

    zmodem_send_subpacket(false);

}

void zmodem_wait_for_zpos_header() {

    bool receiver_wait;

    char *frame_type;

    absolute_time_t receiver_timeout = make_timeout_time_ms(3 * 1000);

    do {

        zmodem_rx_frame_header(1000); 

        receiver_wait = !time_reached(receiver_timeout);

        frame_type = get_zmodem_frame_short_text_from_value(receive_frame.frame_type_number);

        dma_printf("zfile header request response = %s (Z_RPOS expected) \r\n", frame_type);

    } while (receive_frame.frame_type_number != Z_RPOS && receiver_wait == true);

}

void zmodem_send_file_data() {

    send_file.host_file_position = 0;
    send_file.pico_file_position = 0;

    send_file.file_complete = false;

    size_t bytes_read = 0;

    fseek(send_file.pico_file, 0L, SEEK_SET);

    transmit_zdata_header(send_file.pico_file_position);

    dma_printf("zdata send file, starting file read, pico file position = %i\r\n", send_file.pico_file_position);

    do {    

        bytes_read = fread(&send_subpacket.payload_bytes[0], 1, 1024, send_file.pico_file);

        send_subpacket.payload_size = bytes_read;

        send_file.pico_file_position = ftell(send_file.pico_file);

        dma_printf("zdata send file, bytes read = %i, pico file position = %i\r\n", 
            bytes_read, send_file.pico_file_position);

        if (bytes_read == 0) {

            zmodem_send_end_of_file();

        } else if (bytes_read == 1024) {

            if (send_file.pico_file_position == send_file.pico_file_size) {

                zmodem_send_last_payload();

            } else {

                zmodem_send_full_payload();

            }
  
        } else {

            zmodem_send_last_payload();

        }

    } while (bytes_read > 0);

}

void zmodem_send_full_payload() {

    send_file.file_complete = false;

    send_subpacket.type_number = Z_CRCG;

    //dma_printf("zdata full payload, sending go subpacket, pico file position = %i\r\n", send_file.pico_file_position);

    zmodem_send_subpacket(false);
}

void zmodem_send_wait_payload() {

    send_file.file_complete = true;

    send_subpacket.type_number = Z_CRCW;    // W = WAIT , E = END , G = GO , Q = QUERY

    dma_printf("zdata wait payload, sending W subpacket, pico file position = %i\r\n", send_file.pico_file_position);

    zmodem_send_subpacket(false);

    zmodem_rx_frame_header(1000); 

    char *frame_type = get_zmodem_frame_short_text_from_value(receive_frame.frame_type_number);

    dma_printf("send part payload complete, receiver response frame = %s (%i)\r\n", frame_type, receive_frame.frame_type_number);
}


void zmodem_send_part_payload() {

    send_file.file_complete = true;

    send_subpacket.type_number = Z_CRCW;    // use wait packet to cause receiver to send ack

    dma_printf("zdata part payload, sending wait subpacket, pico file position = %i\r\n", send_file.pico_file_position);

    zmodem_send_subpacket(false);

    zmodem_rx_frame_header(1000); 

    char *frame_type = get_zmodem_frame_short_text_from_value(receive_frame.frame_type_number);

    dma_printf("send part payload complete, receiver response frame = %s (%i)\r\n", frame_type, receive_frame.frame_type_number);

    send_file.file_complete = true;

}

void zmodem_send_last_payload() {

    send_file.file_complete = true;

    send_subpacket.type_number = Z_CRCE;

    dma_printf("zdata last payload, sending end subpacket, pico file position = %i\r\n", send_file.pico_file_position);

    zmodem_send_subpacket(false);

}

void zmodem_send_end_of_file() {

    dma_printf("send file complete, sending zeof header, pico file position = %i \r\n", send_file.pico_file_position);

    transmit_zeof_header(send_file.pico_file_position);

    zmodem_rx_frame_header(1000);    // expecting zrinit in response to zeof

    char *frame_type = get_zmodem_frame_short_text_from_value(receive_frame.frame_type_number);

    dma_printf("zdata complete, header request response = %s (Z_RINIT expected) \r\n", frame_type);

}

void zmodem_send_finish_session() {
    
    transmit_fin_position_header(send_file.pico_file_position);

    zmodem_rx_frame_header(1000); 

    char *frame_type = get_zmodem_frame_short_text_from_value(receive_frame.frame_type_number);

    dma_printf("zdata complete, Z_FIN request response = %s (Z_FIN expected) \r\n", frame_type);

    stdio_putchar_raw('O');
    stdio_putchar_raw('O');

}