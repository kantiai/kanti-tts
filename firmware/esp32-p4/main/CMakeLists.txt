# SPDX-License-Identifier: Apache-2.0
set(R ${CMAKE_CURRENT_LIST_DIR}/../../..)
set(E ${R}/engine)
idf_component_register(SRCS main.c ${E}/kt.c ${E}/g2p.c ${E}/kt_dual_freertos.c INCLUDE_DIRS ${E}
                       PRIV_REQUIRES esp_timer esp_psram
                       EMBED_TXTFILES ${R}/test/sentences.txt)
option(KANTI_PLAIN_C "Leave the vector unit out, to compare" OFF)
if(NOT KANTI_PLAIN_C)
    set(VECTOR "-DKT_PIE_P4")
    set(FAST_FLAGS "-DKT_CHIP_FAST;-DKT_PSRAM_UNPACK")
else()
    set(FAST_FLAGS "-DKT_CHIP_FAST;-DKT_RV32_FAST;-DKT_PSRAM_UNPACK")
endif()
set_source_files_properties(${E}/kt.c PROPERTIES COMPILE_OPTIONS "-O2;-ffp-contract=off;${VECTOR};${FAST_FLAGS};-DKT_DUAL;-DKT_WEIGHTS=\"kt_weights.h\";-include;esp_attr.h;-DKT_RAM_ATTR=EXT_RAM_BSS_ATTR;-Wno-error")
set_source_files_properties(${E}/g2p.c PROPERTIES COMPILE_OPTIONS "-Os;-DKT_CHIP;-Wno-error")
set_source_files_properties(${E}/kt_dual_freertos.c PROPERTIES COMPILE_OPTIONS "-DKT_DUAL")
set_source_files_properties(main.c PROPERTIES COMPILE_OPTIONS "${VECTOR}")
