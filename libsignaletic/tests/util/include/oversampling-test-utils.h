#ifndef OVERSAMPLING_TEST_UTILS_H
#define OVERSAMPLING_TEST_UTILS_H

#include <libsignaletic.h>

#define OVERSAMPLING_TEST_PI 3.14159265358979323846

/**
 * The number of samples at the base rate analyzed by a measurement.
 * Its tones complete a whole number of cycles in this window.
 */
#define MEASUREMENT_WINDOW_LENGTH 1024

/**
 * The number of samples at the base rate discarded by a measurement before its
 * window, while the filters settle.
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
 * @brief Returns the highest level of aliasing allowed when oversampling
 * saturateBlock.
 *
 * @param designIdx the index of the design in oversamplingDesigns
 * @param numStages the number of stages (the base-2 logarithm of
 * the factor)
 * @return the highest level of any component that is not a harmonic, in
 * decibels relative to the tone's fundamental
 */
double saturationAliasLimit(size_t designIdx, size_t numStages);

/**
 * @brief Returns the magnitude of one bin of a signal's discrete Fourier
 * transform.
 *
 * Does not apply a window. The signal's components must lie on exact bins. A
 * sine of amplitude a on the bin has a magnitude of a * length / 2.
 *
 * @param signal the signal to measure
 * @param length the number of samples in the signal
 * @param bin the index of the bin, up to length / 2
 * @return the magnitude of the bin
 */
double dftBinMagnitude(const float* signal, size_t length, size_t bin);

/**
 * @brief Fills a buffer with a sine of amplitude 1.0 that completes a whole
 * number of cycles in each period.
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
 * @brief Measures the largest image left by an upsampler for one tone.
 *
 * The images of a tone lie at each multiple of the base sample rate, plus
 * and minus the tone's frequency. Resets the upsampler first.
 *
 * @param upsampler the upsampler to measure
 * @param bin the tone's bin in a window of MEASUREMENT_WINDOW_LENGTH samples
 * @param in a scratch buffer of MEASUREMENT_LENGTH samples
 * @param out a scratch buffer of MEASUREMENT_LENGTH * factor samples
 * @return the level of the largest image in decibels relative to the tone
 */
double measureWorstImage(struct sig_Upsampler* upsampler, size_t bin,
    float* in, float* out);

/**
 * @brief Measures the largest alias left by a downsampler in one bin.
 *
 * The tones that alias to the bin lie at each multiple of the base sample
 * rate, plus and minus the bin's frequency. Measures each one in turn,
 * resetting the downsampler first.
 *
 * @param downsampler the downsampler to measure
 * @param bin the bin in a window of MEASUREMENT_WINDOW_LENGTH output samples
 * @param in a scratch buffer of MEASUREMENT_LENGTH * factor samples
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
 * output samples. Resets the oversampler first.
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
 * The latency is the centroid of the upsampler's impulse response, divided by
 * its factor. Resets the upsampler first.
 *
 * @param upsampler the upsampler to measure
 * @param in a scratch buffer of MEASUREMENT_LENGTH samples
 * @param out a scratch buffer of MEASUREMENT_LENGTH * factor samples
 * @return the latency in samples at the base rate
 */
double measureUpsamplerLatency(struct sig_Upsampler* upsampler, float* in,
    float* out);

/**
 * @brief Measures the latency of a downsampler.
 *
 * Sends an impulse to the downsampler at each position within a base rate
 * sample, resetting it before each one. Interleaving the outputs gives the
 * impulse response at the oversampled rate. The latency is the response's
 * centroid, divided by the downsampler's factor.
 *
 * @param downsampler the downsampler to measure
 * @param in a scratch buffer of MEASUREMENT_LENGTH * factor samples
 * @param out a scratch buffer of MEASUREMENT_LENGTH samples
 * @return the latency in samples at the base rate
 */
double measureDownsamplerLatency(struct sig_Downsampler* downsampler,
    float* in, float* out);

/**
 * @brief Measures the aliasing of a nonlinear processor over a sweep of
 * tones.
 *
 * The tones are sines of amplitude 1.0 on bins 21, 107, 211, 331, and 419 of
 * a window of MEASUREMENT_WINDOW_LENGTH samples. For each one, resets the
 * oversampler and finds the largest component of the output that is not a
 * harmonic of the tone, up to 20 kHz at a base rate of 48 kHz.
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
 * @param userData the processor function's data, such as a Signal to run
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
 * @param userData the data to pass to the function
 * @param amplitude the amplitude of each tone
 * @param in a scratch buffer of MEASUREMENT_LENGTH samples
 * @param out a scratch buffer of MEASUREMENT_LENGTH samples
 * @return the level of the largest component that is not a harmonic, in
 * decibels relative to its tone's fundamental in the output
 */
double measureProcessorAliasSweep(signalProcessor processor, void* userData,
    float amplitude, float* in, float* out);

#endif
