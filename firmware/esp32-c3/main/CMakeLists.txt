# SPDX-License-Identifier: Apache-2.0
set(V ${CMAKE_CURRENT_LIST_DIR}/../voice)           # the voice for the C3
set(E ${CMAKE_CURRENT_LIST_DIR}/../../../engine)    # the word rules, shared with every other build
idf_component_register(SRCS main.c speaker.c ${V}/kt_c3.c ${V}/kt_rv32.S ${E}/g2p.c INCLUDE_DIRS . ${V} ${E}
                       PRIV_REQUIRES esp_driver_uart esp_driver_usb_serial_jtag esp_driver_i2s esp_partition esp_timer esp_system)
set_source_files_properties(${V}/kt_c3.c PROPERTIES COMPILE_OPTIONS "-O2;-fno-strict-aliasing;-fwrapv;-DKT_MAX_TOK=128;-DKT_TICK;-include;kanti_c3.h")
set_source_files_properties(${E}/g2p.c PROPERTIES COMPILE_OPTIONS "-Os;-fno-strict-aliasing;-fwrapv;-DKT_CHIP;-Wno-error")
