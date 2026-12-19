#!/bin/sh
set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

# Run wasm tests
node $SCRIPT_DIR/build/wasm/run_tests.js

# Run the JavaScript bindings tests
node --test $SCRIPT_DIR/tests/test-oversampling-bindings.js
