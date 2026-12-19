#include <oversampling-test-utils.h>
#include <math.h>
#include <stdio.h>

const struct sig_OversamplingDesign* const oversamplingDesigns[
    NUM_OVERSAMPLING_DESIGNS] = {
    &sig_oversampling_fir60,
    &sig_oversampling_fir90,
    &sig_oversampling_iir60,
    &sig_oversampling_iir90
};

const char* const oversamplingDesignNames[NUM_OVERSAMPLING_DESIGNS] = {
    "fir60", "fir90", "iir60", "iir90"
};

const size_t passbandBins[NUM_PASSBAND_BINS] = {
    1, 21, 107, 211, 331, 400, 419, 426
};

const double passbandRippleLimits[NUM_OVERSAMPLING_DESIGNS] = {
    0.05, 0.005, 0.001, 0.001
};

const double rejectionLimits[NUM_OVERSAMPLING_DESIGNS] = {
    -60.0, -90.0, -60.0, -90.0
};

const float firLatencies[2][sig_OVERSAMPLING_MAX_STAGES] = {
    {21.0f, 24.0f, 25.0f, 25.0f},
    {33.0f, 38.0f, 39.0f, 40.0f}
};

static char oversamplingTestMessage[64];

const char* oversamplingCaseMessage(size_t designIdx, size_t numStages,
    const char* detail, size_t value) {
    snprintf(oversamplingTestMessage, sizeof(oversamplingTestMessage),
        "%s at %ux, %s %u", oversamplingDesignNames[designIdx],
        1u << numStages, detail, (unsigned int) value);

    return oversamplingTestMessage;
}

const char* oversamplingMeasurementMessage(size_t designIdx,
    size_t numStages, const char* quantity, double value) {
    snprintf(oversamplingTestMessage, sizeof(oversamplingTestMessage),
        "%s at %ux, %s %.6f", oversamplingDesignNames[designIdx],
        1u << numStages, quantity, value);

    return oversamplingTestMessage;
}

void saturateBlock(float* block, size_t length) {
    for (size_t n = 0; n < length; n++) {
        block[n] = sig_fastTanhf(4.0f * block[n]);
    }
}

double saturationAliasLimit(size_t designIdx, size_t numStages) {
    const double limits[sig_OVERSAMPLING_MAX_STAGES - 1] = {
        -17.0, -31.0, -66.0
    };

    if (numStages < sig_OVERSAMPLING_MAX_STAGES) {
        return limits[numStages - 1];
    }

    return rejectionLimits[designIdx] == -60.0 ? -68.0 : -98.0;
}

double dftBinMagnitude(const float* signal, size_t length, size_t bin) {
    // A rotation by the bin's angle generates each cosine and sine from the
    // previous ones. Its rounding error stays below 1e-11 over the signal
    // lengths that the tests use.
    const double angle = 2.0 * OVERSAMPLING_TEST_PI * (double) bin /
        (double) length;
    const double stepCosine = cos(angle);
    const double stepSine = sin(angle);
    double cosine = 1.0;
    double sine = 0.0;
    double real = 0.0;
    double imaginary = 0.0;

    for (size_t n = 0; n < length; n++) {
        const double sample = (double) signal[n];
        real += sample * cosine;
        imaginary -= sample * sine;

        const double nextCosine = cosine * stepCosine - sine * stepSine;
        sine = sine * stepCosine + cosine * stepSine;
        cosine = nextCosine;
    }

    return sqrt(real * real + imaginary * imaginary);
}

void fillWithTone(float* buffer, size_t length, size_t numCycles,
    size_t period) {
    for (size_t n = 0; n < length; n++) {
        // Reducing the phase to one period keeps it exact for a long buffer.
        const size_t phase = (numCycles * n) % period;
        buffer[n] = (float) sin(2.0 * OVERSAMPLING_TEST_PI * (double) phase /
            (double) period);
    }
}

void oversampleSignal(struct sig_Oversampler* oversampler, const float* in,
    size_t length, size_t blockSize, oversampledProcessor processor,
    float* out) {
    const size_t factor = oversampler->upsampler->factor;
    struct sig_Status status;
    sig_Status_init(&status);

    for (size_t n = 0; n < length; n += blockSize) {
        const size_t remaining = length - n;
        const size_t callLength = remaining < blockSize ? remaining :
            blockSize;

        sig_Upsampler_generate(oversampler->upsampler, (float*) &in[n],
            callLength, oversampler->block, &status);
        if (processor != NULL) {
            processor(FLOAT_ARRAY(oversampler->block), callLength * factor);
        }
        sig_Downsampler_generate(oversampler->downsampler,
            oversampler->block, callLength, &out[n], &status);
    }
}

static double amplitudeToDecibels(double ratio) {
    return 20.0 * log10(ratio);
}

double measureRoundTripGain(struct sig_Oversampler* oversampler, size_t bin,
    float* in, float* out) {
    sig_Oversampler_init(oversampler);
    fillWithTone(in, MEASUREMENT_LENGTH, bin, MEASUREMENT_WINDOW_LENGTH);
    oversampleSignal(oversampler, in, MEASUREMENT_LENGTH,
        MEASUREMENT_BLOCK_SIZE, NULL, out);

    const double magnitude = dftBinMagnitude(&out[MEASUREMENT_WARMUP_LENGTH],
        MEASUREMENT_WINDOW_LENGTH, bin);

    return amplitudeToDecibels(magnitude /
        (0.5 * (double) MEASUREMENT_WINDOW_LENGTH));
}

double measureWorstImage(struct sig_Upsampler* upsampler, size_t bin,
    float* in, float* out) {
    const size_t factor = upsampler->factor;
    const size_t windowLength = MEASUREMENT_WINDOW_LENGTH * factor;
    const float* window = &out[MEASUREMENT_WARMUP_LENGTH * factor];
    struct sig_Status status;
    sig_Status_init(&status);
    sig_Upsampler_init(upsampler);
    fillWithTone(in, MEASUREMENT_LENGTH, bin, MEASUREMENT_WINDOW_LENGTH);

    for (size_t n = 0; n < MEASUREMENT_LENGTH; n += MEASUREMENT_BLOCK_SIZE) {
        sig_Upsampler_generate(upsampler, &in[n], MEASUREMENT_BLOCK_SIZE,
            &out[n * factor], &status);
    }

    // The images lie on both sides of every multiple of the base rate, up
    // to the Nyquist frequency of the oversampled rate.
    double worstImage = 0.0;
    for (size_t m = 1; m <= factor / 2; m++) {
        const size_t centre = m * MEASUREMENT_WINDOW_LENGTH;
        const double lower = dftBinMagnitude(window, windowLength,
            centre - bin);
        worstImage = lower > worstImage ? lower : worstImage;

        if (centre + bin <= windowLength / 2) {
            const double upper = dftBinMagnitude(window, windowLength,
                centre + bin);
            worstImage = upper > worstImage ? upper : worstImage;
        }
    }

    return amplitudeToDecibels(worstImage /
        dftBinMagnitude(window, windowLength, bin));
}

// Returns the level at which a downsampler passes a tone at its input rate
// to a bin of its output, as a ratio of amplitudes.
static double measureFoldedTone(struct sig_Downsampler* downsampler,
    size_t toneBin, size_t bin, float* in, float* out) {
    const size_t factor = downsampler->factor;
    struct sig_Status status;
    sig_Status_init(&status);
    sig_Downsampler_init(downsampler);
    fillWithTone(in, MEASUREMENT_LENGTH * factor, toneBin,
        MEASUREMENT_WINDOW_LENGTH * factor);

    for (size_t n = 0; n < MEASUREMENT_LENGTH; n += MEASUREMENT_BLOCK_SIZE) {
        sig_Downsampler_generate(downsampler, &in[n * factor],
            MEASUREMENT_BLOCK_SIZE, &out[n], &status);
    }

    return dftBinMagnitude(&out[MEASUREMENT_WARMUP_LENGTH],
        MEASUREMENT_WINDOW_LENGTH, bin) /
        (0.5 * (double) MEASUREMENT_WINDOW_LENGTH);
}

double measureWorstAlias(struct sig_Downsampler* downsampler, size_t bin,
    float* in, float* out) {
    const size_t factor = downsampler->factor;
    const size_t inputWindowLength = MEASUREMENT_WINDOW_LENGTH * factor;
    double worstAlias = 0.0;

    for (size_t m = 1; m <= factor / 2; m++) {
        const size_t centre = m * MEASUREMENT_WINDOW_LENGTH;
        const double lower = measureFoldedTone(downsampler, centre - bin,
            bin, in, out);
        worstAlias = lower > worstAlias ? lower : worstAlias;

        if (centre + bin <= inputWindowLength / 2) {
            const double upper = measureFoldedTone(downsampler, centre + bin,
                bin, in, out);
            worstAlias = upper > worstAlias ? upper : worstAlias;
        }
    }

    return amplitudeToDecibels(worstAlias);
}

double measureLatency(struct sig_Oversampler* oversampler, float* in,
    float* out) {
    sig_Oversampler_init(oversampler);
    sig_fillWithSilence(in, MEASUREMENT_LENGTH);
    in[0] = 1.0f;
    oversampleSignal(oversampler, in, MEASUREMENT_LENGTH,
        MEASUREMENT_BLOCK_SIZE, NULL, out);

    double weightedSum = 0.0;
    double sum = 0.0;
    for (size_t n = 0; n < MEASUREMENT_LENGTH; n++) {
        weightedSum += (double) n * (double) out[n];
        sum += (double) out[n];
    }

    return weightedSum / sum;
}

double measureUpsamplerLatency(struct sig_Upsampler* upsampler, float* in,
    float* out) {
    const size_t factor = upsampler->factor;
    struct sig_Status status;
    sig_Status_init(&status);
    sig_Upsampler_init(upsampler);
    sig_fillWithSilence(in, MEASUREMENT_LENGTH);
    in[0] = 1.0f;

    for (size_t n = 0; n < MEASUREMENT_LENGTH; n += MEASUREMENT_BLOCK_SIZE) {
        sig_Upsampler_generate(upsampler, &in[n], MEASUREMENT_BLOCK_SIZE,
            &out[n * factor], &status);
    }

    double weightedSum = 0.0;
    double sum = 0.0;
    for (size_t n = 0; n < MEASUREMENT_LENGTH * factor; n++) {
        weightedSum += (double) n * (double) out[n];
        sum += (double) out[n];
    }

    return weightedSum / sum / (double) factor;
}

double measureDownsamplerLatency(struct sig_Downsampler* downsampler,
    float* in, float* out) {
    const size_t factor = downsampler->factor;
    struct sig_Status status;
    sig_Status_init(&status);
    sig_fillWithSilence(in, MEASUREMENT_LENGTH * factor);

    double weightedSum = 0.0;
    double sum = 0.0;
    for (size_t position = 0; position < factor; position++) {
        sig_Downsampler_init(downsampler);
        in[position] = 1.0f;
        for (size_t n = 0; n < MEASUREMENT_LENGTH;
            n += MEASUREMENT_BLOCK_SIZE) {
            sig_Downsampler_generate(downsampler, &in[n * factor],
                MEASUREMENT_BLOCK_SIZE, &out[n], &status);
        }
        in[position] = 0.0f;

        // Output sample n is the response at n * factor - position samples
        // after the impulse, at the oversampled rate.
        for (size_t n = 0; n < MEASUREMENT_LENGTH; n++) {
            weightedSum += ((double) (n * factor) - (double) position) *
                (double) out[n];
            sum += (double) out[n];
        }
    }

    return weightedSum / sum / (double) factor;
}

// Returns the largest component of a window up to the bin of 20 kHz that is
// not a harmonic of a tone, as a ratio to the tone's fundamental.
static double measureWorstInharmonic(const float* window, size_t bin) {
    // 20 kHz at a base rate of 48 kHz, rounded down to a whole bin.
    const size_t lastBin = MEASUREMENT_WINDOW_LENGTH * 20 / 48;
    double worst = 0.0;

    for (size_t i = 1; i <= lastBin; i++) {
        if (i % bin == 0) {
            continue;
        }

        const double magnitude = dftBinMagnitude(window,
            MEASUREMENT_WINDOW_LENGTH, i);
        worst = magnitude > worst ? magnitude : worst;
    }

    return worst / dftBinMagnitude(window, MEASUREMENT_WINDOW_LENGTH, bin);
}

double measureProcessorAliasSweep(signalProcessor processor, void* userData,
    float amplitude, float* in, float* out) {
    const size_t bins[5] = {21, 107, 211, 331, 419};
    double worst = 0.0;

    for (size_t i = 0; i < 5; i++) {
        fillWithTone(in, MEASUREMENT_LENGTH, bins[i],
            MEASUREMENT_WINDOW_LENGTH);
        for (size_t n = 0; n < MEASUREMENT_LENGTH; n++) {
            in[n] *= amplitude;
        }

        processor(userData, in, MEASUREMENT_LENGTH, out);

        const double inharmonic = measureWorstInharmonic(
            &out[MEASUREMENT_WARMUP_LENGTH], bins[i]);
        worst = inharmonic > worst ? inharmonic : worst;
    }

    return amplitudeToDecibels(worst);
}

struct oversampledProcess {
    struct sig_Oversampler* oversampler;
    oversampledProcessor processor;
};

static void processOversampled(void* userData, const float* in,
    size_t length, float* out) {
    struct oversampledProcess* process =
        (struct oversampledProcess*) userData;

    if (process->oversampler == NULL) {
        for (size_t n = 0; n < length; n++) {
            out[n] = in[n];
        }
        process->processor(out, length);
        return;
    }

    sig_Oversampler_init(process->oversampler);
    oversampleSignal(process->oversampler, in, length,
        MEASUREMENT_BLOCK_SIZE, process->processor, out);
}

double measureAliasSweep(struct sig_Oversampler* oversampler,
    oversampledProcessor processor, float* in, float* out) {
    struct oversampledProcess process = {
        .oversampler = oversampler,
        .processor = processor
    };

    return measureProcessorAliasSweep(processOversampled, &process, 1.0f, in,
        out);
}
