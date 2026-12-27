#!/bin/sh
set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
LIBSIGNALETIC_DIR="$SCRIPT_DIR/../../.."
LIBDAISY_DIR="$LIBSIGNALETIC_DIR/../hosts/daisy/vendor/libDaisy"
BUILD_DIR="$LIBSIGNALETIC_DIR/build/on-device/daisy"

cmake -S "$SCRIPT_DIR" -B "$BUILD_DIR" --no-warn-unused-cli \
    -DCMAKE_TOOLCHAIN_FILE="$LIBDAISY_DIR/cmake/toolchains/stm32h750xx.cmake" \
    -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR"
