cmake_minimum_required(VERSION 3.13)

set(PICO_PLATFORM rp2350)
set(PICO_BOARD pico2)

if(NOT DEFINED ENV{PICO_SDK_PATH})
    message(FATAL_ERROR "Set PICO_SDK_PATH to the path of the Pico SDK.")
endif()

if(DEFINED ENV{PICO_TOOLCHAIN_PATH})
    set(CMAKE_C_COMPILER "$ENV{PICO_TOOLCHAIN_PATH}/bin/arm-none-eabi-gcc")
    set(CMAKE_CXX_COMPILER "$ENV{PICO_TOOLCHAIN_PATH}/bin/arm-none-eabi-g++")
endif()

include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(oversampling-tests-pico C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)

pico_sdk_init()

set(LIBSIGNALETIC_DIR ${CMAKE_CURRENT_LIST_DIR}/../../..)

add_subdirectory(
    ${LIBSIGNALETIC_DIR}/tests/vendor/on-device-testing
    on-device-testing
)

add_executable(oversampling-tests-pico
    main.cpp
    ../test-oversampling-on-device.c
    ${LIBSIGNALETIC_DIR}/tests/util/oversampling-test-utils.c
    ${LIBSIGNALETIC_DIR}/tests/vendor/unity/src/unity.c
    ${LIBSIGNALETIC_DIR}/src/libsignaletic.c
    ${LIBSIGNALETIC_DIR}/vendor/tlsf/tlsf.c
)

target_include_directories(oversampling-tests-pico PRIVATE
    ../include
    ${LIBSIGNALETIC_DIR}/include
    ${LIBSIGNALETIC_DIR}/vendor/tlsf
    ${LIBSIGNALETIC_DIR}/tests/util/include
    ${LIBSIGNALETIC_DIR}/tests/vendor/unity/src
)

target_compile_definitions(oversampling-tests-pico PRIVATE
    ON_DEVICE_TESTING_BUILD_ID="oversampling-tests-pico"
    ON_DEVICE_TESTING_REPORT_STACK=1
)

target_link_libraries(oversampling-tests-pico
    pico_stdlib
    on_device_testing_pico
)

pico_enable_stdio_usb(oversampling-tests-pico 1)

pico_add_extra_outputs(oversampling-tests-pico)
