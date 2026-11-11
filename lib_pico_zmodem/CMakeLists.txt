# lib_pico_zmodem library
#
# In your project:
#     add_subdirectory(path/to/lib_pico_zmodem_Claude/lib_pico_zmodem)
#     target_link_libraries(my_app lib_pico_zmodem)
#
# The application provides dma_printf() (pico_dma_printf.h), for example by
# linking pico_dma_printf from lib_pico_dma_printf.


set(PICO_LIBRARY_NAME lib_pico_zmodem)

add_library(${PICO_LIBRARY_NAME} INTERFACE)

target_sources(${PICO_LIBRARY_NAME} INTERFACE

    ${CMAKE_CURRENT_LIST_DIR}/pico_zmodem_base.c
    ${CMAKE_CURRENT_LIST_DIR}/pico_zmodem_file_tx.c 
    ${CMAKE_CURRENT_LIST_DIR}/pico_zmodem_file_rx.c 
    ${CMAKE_CURRENT_LIST_DIR}/pico_zmodem_rx_file_info.c 
    ${CMAKE_CURRENT_LIST_DIR}/pico_zmodem_rx_file_data.c 

    ${CMAKE_CURRENT_LIST_DIR}/pico_zmodem_frame_rx.c 
    ${CMAKE_CURRENT_LIST_DIR}/pico_zmodem_rx_hex_frame.c 
    ${CMAKE_CURRENT_LIST_DIR}/pico_zmodem_rx_bin_frame.c 

    ${CMAKE_CURRENT_LIST_DIR}/pico_zmodem_tx_hex_frame.c 
    ${CMAKE_CURRENT_LIST_DIR}/pico_zmodem_tx_bin_frame.c 

    ${CMAKE_CURRENT_LIST_DIR}/pico_zmodem_rx_sub_packet.c

    ${CMAKE_CURRENT_LIST_DIR}/pico_zmodem_rx_zdle_values.c

    ${CMAKE_CURRENT_LIST_DIR}/pico_zmodem_tx_zdle_values.c


    ${CMAKE_CURRENT_LIST_DIR}/pico_zmodem_tx_sub_packet.c  

    ${CMAKE_CURRENT_LIST_DIR}/pico_zmodem_crc_tables.c 
        
)

target_include_directories(${PICO_LIBRARY_NAME} INTERFACE

    ${CMAKE_CURRENT_LIST_DIR}

)

target_link_libraries(${PICO_LIBRARY_NAME} INTERFACE

    pico_stdlib
    pico_status_led
 
)

message("-------------------------------------------------------------")
message("--  Building pico zmodem library - ${PICO_LIBRARY_NAME}  ")
message("-------------------------------------------------------------")