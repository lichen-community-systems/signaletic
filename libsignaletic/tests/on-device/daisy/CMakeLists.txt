cmake_minimum_required(VERSION 3.20)

set(LIBSIGNALETIC_DIR ${CMAKE_CURRENT_LIST_DIR}/../../..)
set(LIBDAISY_DIR ${LIBSIGNALETIC_DIR}/../hosts/daisy/vendor/libDaisy)

set(FIRMWARE_NAME oversampling-tests-daisy)
set(FIRMWARE_SOURCES
    main.cpp
    ../test-oversampling-on-device.c
    ${LIBSIGNALETIC_DIR}/tests/util/oversampling-test-utils.c
    ${LIBSIGNALETIC_DIR}/tests/vendor/unity/src/unity.c
    ${LIBSIGNALETIC_DIR}/src/libsignaletic.c
    ${LIBSIGNALETIC_DIR}/vendor/tlsf/tlsf.c
)

project(oversampling-tests-daisy)

include(${LIBDAISY_DIR}/cmake/default_build.cmake)

set_target_properties(${FIRMWARE_NAME} PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
)

target_include_directories(${FIRMWARE_NAME} PRIVATE
    ../include
    ${LIBSIGNALETIC_DIR}/include
    ${LIBSIGNALETIC_DIR}/vendor/tlsf
    ${LIBSIGNALETIC_DIR}/tests/util/include
    ${LIBSIGNALETIC_DIR}/tests/vendor/unity/src
)

target_compile_definitions(${FIRMWARE_NAME} PRIVATE
    ON_DEVICE_TESTING_BUILD_ID="oversampling-tests-daisy"
)

# libDaisy's Makefile compiles with -O2 and without -fno-builtin and -flto.
# The toolchain file, however, sets -Os, -fno-builtin, and -flto.
# These options restore the Makefile's settings.
target_compile_options(${FIRMWARE_NAME} PRIVATE -O2 -fbuiltin -fno-lto)

target_link_options(${FIRMWARE_NAME} PRIVATE -u _printf_float)

add_subdirectory(
    ${LIBSIGNALETIC_DIR}/tests/vendor/on-device-testing
    on-device-testing
)
target_link_libraries(${FIRMWARE_NAME} PRIVATE on_device_testing_daisy)
