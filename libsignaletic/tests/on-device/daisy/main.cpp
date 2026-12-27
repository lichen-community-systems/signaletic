#include "daisy_seed.h"
#include "daisy-test-runner.hpp"
#include "oversampling-on-device-tests.h"

static daisy::DaisySeed hw;
static tickClock testClock;

// At 480 MHz, daisy::System::GetUs() returns to 0 every 17.9 seconds. Any time
// measured across that point will be wrong. This clock keeps counting instead.
static uint32_t microseconds() {
    return tickClock_read(&testClock, daisy::System::GetTick(),
        daisy::System::GetTickFreq() / 1000000);
}

static int runTests() {
    tickClock_init(&testClock, daisy::System::GetTick());

    return runOversamplingOnDeviceTests(microseconds);
}

int main() {
    // Time estimates assume the processor is running at 480 MHz.
    hw.Init(true);

    OnDeviceTesting::runDaisyTests(hw, runTests);
}
