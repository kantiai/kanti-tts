# SPDX-License-Identifier: Apache-2.0
set(R ${CMAKE_CURRENT_LIST_DIR}/../../..)
set(E ${R}/engine)
if(NOT EXISTS ${E}/kt_tables.h)
    message(FATAL_ERROR "Run \"make tables\" in the main folder of the project first")
endif()
idf_component_register(SRCS main.c ${E}/kt.c ${E}/g2p.c ${E}/kt_dual_freertos.c INCLUDE_DIRS ${E}
                       EMBED_TXTFILES ${R}/test/sentences.txt)
set_source_files_properties(${E}/kt.c PROPERTIES COMPILE_OPTIONS "-O2;-ffp-contract=off;-DKT_PIE;-DKT_DUAL;-DKT_CHIP_FAST;-DKT_WEIGHTS=\"kt_weights.h\";-DKT_TABLES=\"kt_tables.h\";-Wno-error")
set_source_files_properties(${E}/g2p.c PROPERTIES COMPILE_OPTIONS "-Os;-DKT_CHIP;-Wno-error")
set_source_files_properties(${E}/kt_dual_freertos.c PROPERTIES COMPILE_OPTIONS "-DKT_DUAL")
