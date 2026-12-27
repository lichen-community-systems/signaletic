// Runs the on-device oversampling tests on a Pico 2.
#include "pico/stdlib.h"
#include "pico-test-runner.hpp"
#include "oversampling-on-device-tests.h"

static int runTests() {
    return runOversamplingOnDeviceTests(time_us_32);
}

int main() {
    stdio_init_all();

    OnDeviceTesting::runPicoTests(runTests);
}
