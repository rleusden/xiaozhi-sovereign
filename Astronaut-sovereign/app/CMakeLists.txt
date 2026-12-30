##
# @file CMakeLists.txt
# SPDX-License-Identifier: Apache-2.0
#/
set(APP_PATH ${CMAKE_CURRENT_LIST_DIR})
set(CHARACTER_SRC ${APP_PATH}/generated/character_data.c)

if (NOT EXISTS ${CHARACTER_SRC})
    message(FATAL_ERROR "Character data is missing. Build with scripts/build.sh, or run scripts/gen_character.py first.")
endif()

aux_source_directory(${APP_PATH}/src APP_SRCS)

add_library(${EXAMPLE_LIB})
target_sources(${EXAMPLE_LIB} PRIVATE ${APP_SRCS} ${CHARACTER_SRC})
target_include_directories(${EXAMPLE_LIB} PRIVATE ${APP_PATH}/include)
target_compile_options(${EXAMPLE_LIB} PRIVATE -Wall -Werror)
