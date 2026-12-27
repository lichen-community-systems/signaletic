#ifndef OVERSAMPLING_TEST_UTILS_H
#define OVERSAMPLING_TEST_UTILS_H

#include <libsignaletic.h>

#define OVERSAMPLING_TEST_PI 3.14159265358979323846

/**
 * The number of samples at the base rate analyzed by a measurement.
 * A measurement's tones are sines on exact bins of a window this length.
 */
#define MEASUREMENT_WINDOW_LENGTH 1024

/**
 * The number of samples at the base rate processed and discarded by a measurement
 * before its window to settle the filters.
 */
#define MEASUREMENT_WARMUP_LENGTH 1024

/**
 * The number of samples at the base rate processed by a measurement.
 */
#define MEASUREMENT_LENGTH (MEASUREMENT_WARMUP_LENGTH + \
    MEASUREMENT_WINDOW_LENGTH)

#define MEASUREMENT_BLOCK_SIZE 64

#define NUM_OVERSAMPLING_DESIGNS 4

extern const struct sig_OversamplingDesign* const oversamplingDesigns[
    NUM_OVERSAMPLING_DESIGNS];

extern const char* const oversamplingDesignNames[NUM_OVERSAMPLING_DESIGNS];

#define NUM_PASSBAND_BINS 8

extern const size_t passbandBins[NUM_PASSBAND_BINS];

extern const double passbandRippleLimits[NUM_OVERSAMPLING_DESIGNS];

extern const double rejectionLimits[NUM_OVERSAMPLING_DESIGNS];

extern const float firLatencies[2][sig_OVERSAMPLING_MAX_STAGES];

const char* oversamplingCaseMessage(size_t designIdx, size_t numStages,
    const char* detail, size_t value);

const char* oversamplingMeasurementMessage(size_t designIdx,
    size_t numStages, const char* quantity, double value);

/**
 * @brief Saturates a block in place using sig_fastTanhf(4x).
 *
 * @param block the samples to process
 * @param length the number of samples in the block
 */
void saturateBlock(float* block, size_t length);

/**
 * @brief Returns the limit of an alias sweep through saturateBlock.
 *
 * @param designIdx the index of the design in oversamplingDesigns
 * @param numStages the number of stages (the base-2 logarithm of
 * the factor)
 * @return the level in decibels below which the oversampler keeps every
 * component that is not a harmonic
 */
double saturationAliasLimit(size_t designIdx, size_t numStages);

/**
 * @brief Returns the magnitude of one bin of a signal's discrete Fourier
 * transform.
 *
 * Accumulates sums as doubles and does not apply a window.
 * The signal's components must lie on exact bins. A sine of amplitude a on
 * the bin has a magnitude of a * length / 2.
 *
 * @param signal the signal to measure
 * @param length the number of samples in the signal
 * @param bin the index of the bin, up to length / 2
 * @return the magnitude of the bin
 */
double dftBinMagnitude(const float* signal, size_t length, size_t bin);

/**
 * @brief Fills a buffer with a sine of amplitude 1.0 for the number of cycles
 * in each period.
 *
 * @param buffer the buffer to fill
 * @param length the number of samples to write
 * @param numCycles the number of cycles in each period
 * @param period the number of samples in a period
 */
void fillWithTone(float* buffer, size_t length, size_t numCycles,
    size_t period);

/**
 * @brief Processes a block of samples in place at the oversampled rate.
 *
 * @param block the samples to process
 * @param length the number of samples in the block
 */
typedef void (*oversampledProcessor)(float* block, size_t length);

/**
 * @brief Oversamples a signal in calls of up to blockSize samples.
 *
 * @param oversampler the oversampler to use
 * @param in the input samples
 * @param length the number of input samples
 * @param blockSize the largest number of input samples in one call, which
 * must not exceed the oversampler's maximum block size
 * @param processor the processing to apply at the oversampled rate, or NULL
 * for none
 * @param out the output samples
 */
void oversampleSignal(struct sig_Oversampler* oversampler, const float* in,
    size_t length, size_t blockSize, oversampledProcessor processor,
    float* out);

/**
 * @brief Measures the gain of a round trip through an oversampler at one
 * frequency.
 *
 * Resets the oversampler first.
 *
 * @param oversampler the oversampler to measure
 * @param bin the tone's bin in a window of MEASUREMENT_WINDOW_LENGTH samples
 * @param in a scratch buffer of MEASUREMENT_LENGTH samples
 * @param out a scratch buffer of MEASUREMENT_LENGTH samples
 * @return the gain in decibels
 */
double measureRoundTripGain(struct sig_Oversampler* oversampler, size_t bin,
    float* in, float* out);

/**
 * @brief Measures the largest left by an upsampler for one tone.
 *
 * The images of a tone lie at each multiple of the base sample rate, plus
 * and minus the tone's frequency. The function resets the upsampler first.
 *
 * @param upsampler the upsampler to measure
 * @param bin the tone's bin in a window of MEASUREMENT_WINDOW_LENGTH samples
 * @param in a scratch buffer of MEASUREMENT_LENGTH samples
 * @param out a scratch buffer of MEASUREMENT_LENGTH multiplied by the
 * upsampler's factor samples
 * @return the level of the largest image in decibels relative to the tone
 */
double measureWorstImage(struct sig_Upsampler* upsampler, size_t bin,
    float* in, float* out);

/**
 * @brief Measures the largest alias that a downsampler leaves of the tones
 * that fold onto one bin.
 *
 * Those tones lie at each multiple of the base sample rate, plus and minus
 * the bin's frequency. Measures each tone in turn, resetting the downsampler
 * before each one.
 *
 * @param downsampler the downsampler to measure
 * @param bin the bin in a window of MEASUREMENT_WINDOW_LENGTH output samples
 * that the tones fold onto
 * @param in a scratch buffer of MEASUREMENT_LENGTH multiplied by the
 * downsampler's factor samples
 * @param out a scratch buffer of MEASUREMENT_LENGTH samples
 * @return the level of the largest alias in decibels relative to its tone
 */
double measureWorstAlias(struct sig_Downsampler* downsampler, size_t bin,
    float* in, float* out);

/**
 * @brief Measures the latency of a round trip through an oversampler.
 *
 * The latency is the centroid of the round trip's impulse response: the sum
 * of each output sample multiplied by its index, divided by the sum of the
 * output samples. The function resets the oversampler first.
 *
 * @param oversampler the oversampler to measure
 * @param in a scratch buffer of MEASUREMENT_LENGTH samples
 * @param out a scratch buffer of MEASUREMENT_LENGTH samples
 * @return the latency in samples at the base rate
 */
double measureLatency(struct sig_Oversampler* oversampler, float* in,
    float* out);

/**
 * @brief Measures the latency of an upsampler.
 *
 * The latency is the centroid of the upsampler's response to an impulse,
 * divided by the upsampler's factor.
 *
 * Resets the upsampler first.
 *
 * @param upsampler the upsampler to measure
 * @param in a scratch buffer of MEASUREMENT_LENGTH samples
 * @param out a scratch buffer of MEASUREMENT_LENGTH samples multiplied by
 * the upsampler's factor
 * @return the latency in samples at the base rate
 */
double measureUpsamplerLatency(struct sig_Upsampler* upsampler, float* in,
    float* out);

/**
 * @brief Measures the latency of a downsampler.
 *
 * Sends an impulse to the downsampler once for each position
 * within a base-rate sample, resetting the downsampler before each one.
 * The interleaved outputs are the impulse response of the downsampler's
 * filters at the oversampled rate. The latency is the centroid of the
 * response, divided by the downsampler's factor.
 *
 * @param downsampler the downsampler to measure
 * @param in a scratch buffer of MEASUREMENT_LENGTH samples multiplied by
 * the downsampler's factor
 * @param out a scratch buffer of MEASUREMENT_LENGTH samples
 * @return the latency in samples at the base rate
 */
double measureDownsamplerLatency(struct sig_Downsampler* downsampler,
    float* in, float* out);

/**
 * @brief Measures the aliasing of a nonlinear processor over a sweep of
 * tones.
 *
 * The sweep's tones are sines of amplitude 1.0 on bins 21, 107, 211, 331,
 * and 419 of a window of MEASUREMENT_WINDOW_LENGTH samples. For each tone,
 * the function resets the oversampler and finds the largest component of the
 * output that is not a harmonic of the tone. It searches up to bin 426,
 * which is 20 kHz at a base rate of 48 kHz.
 *
 * @param oversampler the oversampler to measure, or NULL to apply the
 * processor at the base rate
 * @param processor the processing to apply at the oversampled rate
 * @param in a scratch buffer of MEASUREMENT_LENGTH samples
 * @param out a scratch buffer of MEASUREMENT_LENGTH samples
 * @return the level of the largest such component over the sweep, in
 * decibels relative to its tone's fundamental in the output
 */
double measureAliasSweep(struct sig_Oversampler* oversampler,
    oversampledProcessor processor, float* in, float* out);

/**
 * @brief A function that processes a signal.
 *
 * @param userData the processor function's data, such as a node to run
 * @param in the input samples
 * @param length the number of samples, which is a multiple of
 * MEASUREMENT_BLOCK_SIZE
 * @param out the output samples
 */
typedef void (*signalProcessor)(void* userData, const float* in,
    size_t length, float* out);

/**
 * @brief Measures the aliasing of a processor function over a sweep of tones.
 *
 * @param processor the function to measure
 * @param userData the data to pass to the function unchanged
 * @param amplitude the amplitude of each tone
 * @param in a scratch buffer of MEASUREMENT_LENGTH samples
 * @param out a scratch buffer of MEASUREMENT_LENGTH samples
 * @return the level of the largest component that is not a harmonic, in
 * decibels relative to its tone's fundamental in the output
 */
double measureProcessorAliasSweep(signalProcessor processor, void* userData,
    float amplitude, float* in, float* out);

#endif
