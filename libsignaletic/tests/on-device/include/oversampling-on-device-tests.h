#ifndef OVERSAMPLING_ON_DEVICE_TESTS_H
#define OVERSAMPLING_ON_DEVICE_TESTS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Returns the time since an arbitrary start.
 *
 * @return the time in microseconds, which may wrap around
 */
typedef uint32_t (*microsecondClock)(void);

/**
 * @brief A microsecond clock that counts the ticks of a 32-bit timer.
 */
struct tickClock {
    /**
     * @brief The timer's value at the last reading.
     */
    uint32_t lastTick;

    /**
     * @brief The number of ticks counted since the clock was initialised.
     */
    uint64_t elapsedTicks;
};

/**
 * @brief Starts a tick clock at zero.
 *
 * @param self the clock to initialise
 * @param tick the timer's current value
 */
void tickClock_init(struct tickClock* self, uint32_t tick);

/**
 * @brief Reads a tick clock.
 *
 * The caller must read the clock more frequently than the timer wraps around.
 *
 * @param self the clock to read
 * @param tick the timer's current value
 * @param ticksPerMicrosecond the number of timer ticks in a microsecond
 * @return the time since the clock was initialised in microseconds, which
 * wraps around at 2^32
 */
uint32_t tickClock_read(struct tickClock* self, uint32_t tick,
    uint32_t ticksPerMicrosecond);

/**
 * @brief Runs the on-device oversampling.
 *
 * @param clock the clock used for timing round trips
 * @return the number of tests that failed
 */
int runOversamplingOnDeviceTests(microsecondClock clock);

#ifdef __cplusplus
}
#endif

#endif
