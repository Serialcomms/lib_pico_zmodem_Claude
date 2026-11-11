
set(PICO_LIBRARY_NAME lib_pico_zmodem)

add_library(${PICO_LIBRARY_NAME} INTERFACE)

target_sources(${PICO_LIBRARY_NAME} INTERFACE

    pico_zmodem_base.c
    pico_zmodem_file_tx.c 
    pico_zmodem_file_rx.c 
    pico_zmodem_rx_file_info.c 
    pico_zmodem_rx_file_data.c 

    pico_zmodem_frame_rx.c 
    pico_zmodem_rx_hex_frame.c 
    pico_zmodem_rx_bin_frame.c 

    pico_zmodem_tx_hex_frame.c 

    pico_zmodem_rx_sub_packet.c

    pico_zmodem_rx_zdle_values.c

    pico_zmodem_tx_zdle_values.c

    pico_zmodem_rx_sub_packet.c 

    pico_zmodem_tx_sub_packet.c  

    pico_zmodem_crc_tables.c 
        
)

target_include_directories(${PICO_LIBRARY_NAME} INTERFACE

    ${CMAKE_CURRENT_SOURCE_DIR}/

)

target_link_libraries(${PICO_LIBRARY_NAME} INTERFACE

    pico_stdlib
    pico_status_led
 
)

message("-------------------------------------------------------------")
message("--  Building pico zmodem library - ${PICO_LIBRARY_NAME}  ")
message("-------------------------------------------------------------")