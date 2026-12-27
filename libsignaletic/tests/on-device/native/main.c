#include <time.h>
#include <oversampling-on-device-tests.h>

static uint32_t microseconds(void) {
    return (uint32_t) ((uint64_t) clock() * 1000000 / CLOCKS_PER_SEC);
}

int main(void) {
    return runOversamplingOnDeviceTests(microseconds);
}
