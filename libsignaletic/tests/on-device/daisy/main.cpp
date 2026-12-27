#include "daisy_seed.h"
#include "daisy-test-runner.hpp"
#include "oversampling-on-device-tests.h"

static daisy::DaisySeed hw;
static tickClock testClock;

// daisy::System::GetUs() divides a 32-bit tick count by the number of ticks
// in a microsecond. Its value wraps to 0 every 17.9 seconds at 480 MHz.
// A time measured across that point will be wrong. This clock counts the
// ticks between its readings.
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
