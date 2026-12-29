cmake_minimum_required(VERSION 3.15)
project(qwz LANGUAGES C)

set(QWZ_OUTPUT_LIMIT_MIB 256 CACHE STRING
    "Maximum output per encode or decode call in MiB")
if(NOT QWZ_OUTPUT_LIMIT_MIB MATCHES "^[1-9][0-9]*$")
    message(FATAL_ERROR "QWZ_OUTPUT_LIMIT_MIB must be a positive integer")
endif()
add_compile_definitions(QWZ_OUTPUT_LIMIT_MIB=${QWZ_OUTPUT_LIMIT_MIB})

# When embedded, inherit the parent's compiler settings.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR AND NOT MSVC)
    add_compile_options(-std=gnu89)
endif()

add_library(qwz STATIC
    # Shared buffers and messages
    src/buffer.c
    src/error.c
    src/binary.c
    src/operations.c

    # Range coding and compression data
    src/range.c
    src/frequency.c
    src/dictionary.c

    # Demo state
    src/state.c
    src/identity.c
    src/remaps.c
    src/prediction.c

    # QuakeWorld protocol parsing
    src/protocol/tracker.c
    src/protocol/player.c
    src/protocol/entities.c
    src/protocol/packetentities.c

    # QWZ decoding
    src/decoder/decode.c
    src/decoder/range.c
    src/decoder/packet.c
    src/decoder/service.c
    src/decoder/effects.c
    src/decoder/text.c
    src/decoder/players.c
    src/decoder/entities.c

    # QWZ encoding
    src/encoder/encode.c
    src/encoder/range.c
    src/encoder/packet.c
    src/encoder/service.c
    src/encoder/effects.c
    src/encoder/text.c
    src/encoder/players.c
    src/encoder/entities.c
)
add_library(libqwz::qwz ALIAS qwz)

if(UNIX)
    target_link_libraries(qwz PRIVATE m)
endif()

target_include_directories(qwz
    PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    PRIVATE src
)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    include(GNUInstallDirs)

    install(TARGETS qwz EXPORT qwz-targets
        INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    )
    install(FILES include/qwz.h TYPE INCLUDE)
    install(EXPORT qwz-targets
        NAMESPACE libqwz::
        FILE libqwz-config.cmake
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/libqwz"
    )
endif()
