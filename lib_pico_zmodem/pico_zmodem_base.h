#ifndef PICO_ZMODEM_BASE_H
#define PICO_ZMODEM_BASE_H

// ASCII control characters

#define SOH         0x01
#define STX         0x02
#define EOT         0x04
#define ENQ         0x05
#define ACK         0x06
#define LF          0x0a
#define CR          0x0d
#define XON         0x11
#define XOFF        0x13
#define NAK         0x15
#define CAN         0x18

#define Z_MAXHLEN    0x10    // maximum header information length
#define Z_MAXSPLEN   0x400   // maximum subpacket length 

#define Z_PAD        0x2a    // pad character * begins frames
#define Z_DLE        0x18    // ctrl-x zmodem escape
#define Z_DLEE       0x58    // escaped ZDLE

#define Z_BIN        0x41    // binary frame indicator (CRC16)
#define Z_HEX        0x42    // hex frame indicator
#define Z_BIN32      0x43    // binary frame indicator (CRC32)
#define Z_BINR32     0x44    // run length encoded binary frame (CRC32)

#define Z_VBIN       0x61    // variable binary frame indicator (CRC16)
#define Z_VHEX       0x62    // variable hex frame indicator
#define Z_VBIN32     0x63    // variable binary frame indicator (CRC32)
#define Z_VBINR32    0x64    // variable run length encoded binary frame (CRC32)

#define Z_RESC       0x7e    // run length encoding flag / escape character

// ZDLE sequences


/* ZDLE sequences */
#define Z_CRCE 'h'   /* CRC next, frame ends, header packet follows */
#define Z_CRCG 'i'   /* CRC next, frame continues nonstop */
#define Z_CRCQ 'j'   /* CRC next, frame continues, ZACK expected */
#define Z_CRCW 'k'   /* CRC next, ZACK expected, end of frame */
#define Z_RUB0 'l'   /* Translate to rubout 0177 */
#define Z_RUB1 'm'   /* Translate to rubout 0377 */

 
//#define Z_CRCE      0x68    // CRC next, frame ends, header packet follows 
//#define Z_CRCG      0x69    // CRC next, frame continues nonstop 
//#define Z_CRCQ      0x6a    // CRC next, frame continuous, ZACK expected 
//#define Z_CRCW      0x6b    // CRC next, frame ends,       ZACK expected 
//#define Z_RUB0      0x6c    // translate to rubout 0x7f 
//#define Z_RUB1      0x6d    // translate to rubout 0xff 

// frame specific data.
// entries are prefixed with their location in the header array.
// Byte positions within header array

//#define FTYPE 0 // frame type 

#define ZF0 4 // First flags byte 
#define ZF1 3
#define ZF2 2
#define ZF3 1

#define ZP0 1 // Low order 8 bits of position 
#define ZP1 2
#define ZP2 3
#define ZP3 4 // High order 8 bits of file position 

// ZRINIT frame -> zmodem receiver capability flags
 
#define ZF0_CANFDX  0x01    // Receiver can send and receive true full duplex 
#define ZF0_CANOVIO 0x02    // receiver can receive data during disk I/O 
#define ZF0_CANBRK  0x04    // receiver can send a break signal 
#define ZF0_CANCRY  0x08    // Receiver can decrypt DONT USE 
#define ZF0_CANLZW  0x10    // Receiver can uncompress DONT USE 
#define ZF0_CANFC32 0x20    // Receiver can use 32 bit Frame Check 
#define ZF0_ESCCTL  0x40    // Receiver expects ctl chars to be escaped 
#define ZF0_ESC8    0x80    // Receiver expects 8th bit to be escaped 

#define ZF1_CANVHDR 0x01 // Variable headers OK 

// ZSINIT frame -> zmodem sender capability
 
#define ZF0_TESCCTL 0x40    // Transmitter expects ctl chars to be escaped 
#define ZF0_TESC8   0x80    // Transmitter expects 8th bit to be escaped 

#define ZATTNLEN    0x20    // Max length of attention string 
#define ALTCOFF ZF1         // Offset to alternate canit string, 0 if not used 

// ZFILE frame -> Conversion options one of these in ZF0
 
#define ZF0_ZCBIN   1       // Binary transfer - inhibit conversion 
#define ZF0_ZCNL    2       // Convert NL to local end of line convention 
#define ZF0_ZCRESUM 3       // Resume interrupted file transfer 

// Management include options, one of these ored in ZF1
 
#define ZF1_ZMSKNOLOC   0x80    // Skip file if not present at rx 
#define ZF1_ZMMASK      0x1f    // Mask for the choices below 
#define ZF1_ZMNEWL         1    // Transfer if source newer or longer 
#define ZF1_ZMCRC          2    // Transfer if different file CRC or length 
#define ZF1_ZMAPND         3    // Append contents to existing file (if any) 
#define ZF1_ZMCLOB         4    // Replace existing file 
#define ZF1_ZMNEW          5    // Transfer if source newer 
#define ZF1_ZMDIFF         6    // Transfer if dates or lengths different 
#define ZF1_ZMPROT         7    // Protect destination file 
#define ZF1_ZMCHNG         8    // Change filename if destination exists 

// Transport options, one of these in ZF2
 
#define ZF2_ZTNOR 0             // no compression 
#define ZF2_ZTLZW 1             // Lempel-Ziv compression 
#define ZF2_ZTRLE 3             // Run Length encoding 

// Extended options for ZF3, bit encoded
 
#define ZF3_ZCANVHDR    0x01    // Variable headers OK 
                        
#define ZF3_ZRWOVR      0x04    // byte position for receive window override/256 
#define ZF3_ZXSPARS     0x40    // encoding for sparse file operations 

// ZCOMMAND frame
 
#define ZF0_ZCACK1      0x01 // Acknowledge, then do command 

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef struct ZMODEM_ZF1_OPTIONS_PROFILE {

    bool skip_if_file_not_present_at_rx;
    bool transfer_if_file_newer_or_longer;
    bool transfer_if_crc_or_length_unequal;
    bool transfer_if_dates_or_lengths_unequal;
    bool append_to_existing_file;
    bool replace_existing_file;
    bool transfer_if_source_newer_or_longer;
    bool protect_existing_destination_file;
    bool change_filename_if_destination_exists;

} zmodem_zf1_options_t;

typedef struct ZMODEM_TRANSFER_PEER_PROFILE {

    bool peer_initialised;
    bool crc_16_requested;
    bool crc_32_requested;
    bool can_full_duplex;
    bool can_overlap_io;
    bool can_send_break;
    bool expects_zdle_control;
    bool expects_zdle_bit_8;
    size_t send_file_number;
    size_t files_remaining;
    size_t total_file_count;
    uint32_t total_byte_count;
    uint32_t window_size;
    FILE *current_file;

    zmodem_zf1_options_t zf1_options;


} zmodem_transfer_peer_t;

typedef struct ZMODEM_FILE_TYPE_PROFILE {

    FILE *pico_file;
    bool file_complete;
    uint8_t files_waiting;
    char host_file_name[32];
    char pico_file_name[32];
    uint32_t host_file_size;
    uint32_t pico_file_size;
    uint32_t host_file_position;
    uint32_t pico_file_position;
   
} zmodem_file_t;

typedef void (*frame_function_t)();

typedef const struct ZMODEM_FRAME_TYPE_PROFILE {

    frame_function_t frame_type_handler;
    char *ZMODEM_FRAME_TEXT_SHORT;
    char *ZMODEM_FRAME_TEXT_FULL;
    
} zmodem_frame_lookup_type_t;

typedef const struct ZMODEM_ZDLE_TYPE_PROFILE {

    char *ZMODEM_ZDLE_TEXT_SHORT;
    char *ZMODEM_ZDLE_TEXT_FULL;

} zmodem_zdle_lookup_type_t;

typedef struct ZMODEM_FRAME_HEADER_PROFILE {

    bool    frame_valid;
    bool    frame_timeout;
    uint8_t frame_encoding;             // char A or B or C only
    uint8_t frame_type_number;          // ZRINIT, ZFILE etc.
    uint8_t frame_header_length;        // number of header bytes received, excluding terminator(s) 
    uint8_t frame_info_bytes[18];       // frame-type specific, terminated with LF + extra for tail chars
    uint8_t frame_info_length;          // number of bytes recevied, excluding terminator(s)         // 
    uint8_t frame_header_flags[4];      // frame header flags F3 F2 F1 F0
    uint8_t frame_file_position[4];     // file position bytes P0 P1 P2 P3
    uint8_t frame_checksum_bytes[4];
    uint32_t frame_position;            // P0..P3 as a number (ZRPOS, ZDATA, ZEOF, ZACK)
   
} zmodem_frame_t;

typedef struct ZMODEM_SUBPACKET_PROFILE {

    uint8_t type_number;
    size_t payload_size;
    uint32_t payload_offset;
    uint16_t CRC16;
    uint32_t CRC32;
    char payload_bytes[1040];
    char checksum_bytes[4];
    bool    subpacket_end;
    bool    nak_rejected;
    bool    frame_continues;
    bool    data_frame_end;
    bool    payload_full;
    bool    ack_expected;
    bool    timeout;
    bool    crc_valid;          // checksum matched
    bool    cancelled;          // sender sent the CAN abort sequence

} zmodem_subpacket_t;

char *get_zmodem_frame_short_text_from_value(int zmodem_frame_type);
char *get_zmodem_frame_full_text_from_value(int zmodem_frame_type);

char *get_zmodem_zdle_short_text_from_value(int zmodem_zdle_type);
char *get_zmodem_zdle_full_text_from_value(int zmodem_zdle_type);

typedef enum zmodem_frame_type_numbers_profile {
   
    Z_RQINIT    = 0,      // request receive init (s->r) 
    Z_RINIT     = 1,      // receive init (r->s) 
    Z_SINIT     = 2,      // send init sequence (optional) (s -> r) 
    Z_ACK       = 3,      // ack to ZRQINIT ZRINIT or ZSINIT (s<->r) 
    Z_FILE      = 4,      // file name (s->r) 
    Z_SKIP      = 5,      // skip this file (r->s) 
    Z_NAK       = 6,      // last packet was corrupted (?) 
    Z_ABORT     = 7,      // abort batch transfers (?) 
    Z_FIN       = 8,      // finish session (s<->r) 
    Z_RPOS      = 9,      // resume data transmission here (r->s) 
    Z_DATA      = 10,     // data packet(s) follow (s->r) 
    Z_EOF       = 11,     // end of file reached (s->r) 
    Z_FERR      = 12,     // fatal read or write error detected (?) 
    Z_CRC       = 13,     // request for file CRC and response (?) 
    Z_CHALLENGE = 14,     // security challenge (r->s) 
    Z_COMPL     = 15,     // request is complete (?) 
    Z_CAN       = 16,     // pseudo frame;  other end cancelled session with 5* CAN 
    Z_FREECNT   = 17,     // request free bytes on file system (s->r) 
    Z_COMMAND   = 18,     // issue command (s->r) 
    Z_STDERR    = 19,     // output data to stderr (??) 
    
    Z_WAITING   = 20,
    Z_SENDING   = 21,
    Z_RECEIVE   = 22,
    Z_TIMEOUT   = 23,       // pseudo frame type
    Z_INVALID   = 24,       // pseudo frame type: header garbled or checksum wrong
   

} zmodem_frame_type_numbers;

uint8_t convert_ascii_char_to_byte(char ascii_char);
uint8_t convert_ascii_char_pair_to_byte(char high, char low);

uint32_t convert_ascii_to_unsigned_integer(const char *c);


#endif