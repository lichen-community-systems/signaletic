#include <math.h>
#include <stdio.h>
#include <unity.h>
#include <libsignaletic.h>
#include <oversampling-test-utils.h>
#include <oversampling-on-device-tests.h>

#define HEAP_SIZE 65536

static uint8_t heapMemory[HEAP_SIZE];

static struct sig_AllocatorHeap heap = {
    .length = HEAP_SIZE,
    .memory = (void*) heapMemory
};

static struct sig_Allocator allocator = {
    .impl = &sig_TLSFAllocatorImpl,
    .heap = &heap
};

static float measurementInput[MEASUREMENT_LENGTH];
static float measurementOutput[MEASUREMENT_LENGTH];

static microsecondClock microseconds;

void setUp(void) {
    allocator.impl->init(&allocator);
}

void tearDown(void) {
}

static struct sig_Oversampler* newOversampler(size_t designIdx,
    size_t numStages, size_t maxBlockSize) {
    struct sig_Status status;
    sig_Status_init(&status);

    struct sig_Oversampler* oversampler = sig_Oversampler_new(&allocator,
        oversamplingDesigns[designIdx], (uint8_t) (1 << numStages),
        maxBlockSize, &status);
    TEST_ASSERT_NOT_NULL_MESSAGE(oversampler,
        oversamplingCaseMessage(designIdx, numStages, "block size",
            maxBlockSize));

    return oversampler;
}

static void test_sig_Oversampler_passbandRipple(void) {
    for (size_t i = 0; i < NUM_OVERSAMPLING_DESIGNS; i++) {
        for (size_t numStages = 1; numStages <= sig_OVERSAMPLING_MAX_STAGES;
            numStages++) {
            struct sig_Oversampler* oversampler = newOversampler(i,
                numStages, MEASUREMENT_BLOCK_SIZE);

            for (size_t j = 0; j < NUM_PASSBAND_BINS; j++) {
                double gain = measureRoundTripGain(oversampler,
                    passbandBins[j], measurementInput, measurementOutput);

                TEST_ASSERT_TRUE_MESSAGE(
                    fabs(gain) <= passbandRippleLimits[i],
                    oversamplingMeasurementMessage(i, numStages,
                        "round-trip gain in dB", gain));
            }

            sig_Oversampler_destroy(&allocator, oversampler);
        }
    }
}

static void test_sig_Oversampler_latency(void) {
    for (size_t i = 0; i < NUM_OVERSAMPLING_DESIGNS; i++) {
        for (size_t numStages = 1; numStages <= sig_OVERSAMPLING_MAX_STAGES;
            numStages++) {
            struct sig_Oversampler* oversampler = newOversampler(i,
                numStages, MEASUREMENT_BLOCK_SIZE);

            double centroid = measureLatency(oversampler, measurementInput,
                measurementOutput);

            if (oversamplingDesigns[i]->type == SIG_FILTER_HALFBAND_FIR) {
                TEST_ASSERT_EQUAL_FLOAT_MESSAGE(
                    firLatencies[i][numStages - 1], oversampler->latency,
                    oversamplingCaseMessage(i, numStages, "stages",
                        numStages));
            }
            TEST_ASSERT_TRUE_MESSAGE(
                fabs(centroid - (double) oversampler->latency) <= 0.001,
                oversamplingMeasurementMessage(i, numStages,
                    "centroid of the impulse response", centroid));

            sig_Oversampler_destroy(&allocator, oversampler);
        }
    }
}

static void test_sig_Oversampler_aliasSweep(void) {
    for (size_t i = 0; i < NUM_OVERSAMPLING_DESIGNS; i++) {
        for (size_t numStages = 1; numStages <= sig_OVERSAMPLING_MAX_STAGES;
            numStages++) {
            struct sig_Oversampler* oversampler = newOversampler(i,
                numStages, MEASUREMENT_BLOCK_SIZE);

            double alias = measureAliasSweep(oversampler, saturateBlock,
                measurementInput, measurementOutput);

            TEST_ASSERT_TRUE_MESSAGE(
                alias <= saturationAliasLimit(i, numStages),
                oversamplingMeasurementMessage(i, numStages,
                    "worst alias in dB", alias));

            sig_Oversampler_destroy(&allocator, oversampler);
        }
    }
}

#define TIMING_SIGNAL_LENGTH 1920
#define TIMING_REPETITIONS 25
#define TIMING_ESTIMATE_BLOCK_SIZE 48
#define NUM_TIMING_BLOCK_SIZES 2

static const size_t timingBlockSizes[NUM_TIMING_BLOCK_SIZES] = {
    2, TIMING_ESTIMATE_BLOCK_SIZE
};

static const uint32_t daisyEstimates[NUM_OVERSAMPLING_DESIGNS][
    sig_OVERSAMPLING_MAX_STAGES] = {
    {9, 15, 23, 39},
    {14, 23, 34, 50},
    {9, 19, 39, 63},
    {13, 27, 47, 87}
};

static uint32_t timeRoundTrip(struct sig_Oversampler* oversampler,
    size_t blockSize) {
    const uint32_t numBlocks = (uint32_t) (TIMING_REPETITIONS *
        TIMING_SIGNAL_LENGTH / blockSize);
    sig_Oversampler_init(oversampler);

    const uint32_t start = microseconds();
    for (size_t i = 0; i < TIMING_REPETITIONS; i++) {
        oversampleSignal(oversampler, measurementInput,
            TIMING_SIGNAL_LENGTH, blockSize, NULL, measurementOutput);
    }
    const uint32_t elapsed = microseconds() - start;

    return (uint32_t) ((uint64_t) elapsed * 1000 / numBlocks);
}

static char timingMessage[96];

static const char* roundTripTimeMessage(size_t designIdx, size_t numStages,
    size_t blockSize, uint32_t time) {
    int length = snprintf(timingMessage, sizeof(timingMessage),
        "%s at %ux, block size %u: %lu ns per block",
        oversamplingDesignNames[designIdx], 1u << numStages,
        (unsigned int) blockSize, (unsigned long) time);

    if (blockSize == TIMING_ESTIMATE_BLOCK_SIZE) {
        snprintf(&timingMessage[length], sizeof(timingMessage) - length,
            " (estimated %lu ns on a Daisy)", (unsigned long)
            daisyEstimates[designIdx][numStages - 1] * 1000);
    }

    return timingMessage;
}

static void test_sig_Oversampler_roundTripTime(void) {
    fillWithTone(measurementInput, TIMING_SIGNAL_LENGTH, 107,
        MEASUREMENT_WINDOW_LENGTH);

    for (size_t i = 0; i < NUM_OVERSAMPLING_DESIGNS; i++) {
        for (size_t numStages = 1; numStages <= sig_OVERSAMPLING_MAX_STAGES;
            numStages++) {
            for (size_t j = 0; j < NUM_TIMING_BLOCK_SIZES; j++) {
                // A cascade's buffer lengths depend on its maximum block
                // size, so each block size is timed on an oversampler
                // constructed for it.
                struct sig_Oversampler* oversampler = newOversampler(i,
                    numStages, timingBlockSizes[j]);
                uint32_t time = timeRoundTrip(oversampler,
                    timingBlockSizes[j]);

                TEST_ASSERT_GREATER_THAN_UINT32_MESSAGE(0, time,
                    oversamplingCaseMessage(i, numStages, "block size",
                        timingBlockSizes[j]));
                TEST_MESSAGE(roundTripTimeMessage(i, numStages,
                    timingBlockSizes[j], time));
                sig_Oversampler_destroy(&allocator, oversampler);
            }
        }
    }
}

#define LADDER_REGION_FACTOR 4

#define LADDER_FREQUENCY 20000.0f

struct ladderCondition {
    float resonance;
    float amplitude;
};

#define NUM_LADDER_CONDITIONS 3

static const struct ladderCondition ladderConditions[
    NUM_LADDER_CONDITIONS] = {
    {0.0f, 1.0f},
    {0.0f, 4.0f},
    {1.0f, 1.0f}
};

struct ladderChain {
    struct sig_AudioSettings* audioSettings;
    struct sig_SignalContext* context;
    struct sig_SignalContext* region;
    struct sig_dsp_Upsample* upsample;
    struct sig_dsp_Ladder* ladder;
    struct sig_dsp_Downsample* downsample;
    float_array_ptr source;
    float_array_ptr frequency;
    float_array_ptr resonance;
    float_array_ptr out;
};

static struct ladderChain ladderChain;

static void newLadderRegion(struct ladderChain* chain,
    const struct sig_OversamplingDesign* design) {
    struct sig_Status status;
    sig_Status_init(&status);

    chain->region = sig_SignalContext_newOversampled(&allocator,
        chain->context, LADDER_REGION_FACTOR, &status);
    chain->upsample = sig_dsp_Upsample_new(&allocator, chain->context,
        chain->region, design, &status);
    TEST_ASSERT_NOT_NULL(chain->upsample);
    chain->downsample = sig_dsp_Downsample_new(&allocator, chain->context,
        chain->region, design, &status);
    TEST_ASSERT_NOT_NULL(chain->downsample);
    chain->ladder = sig_dsp_Ladder_new(&allocator, chain->region);
    sig_filter_Ladder_init(&chain->ladder->state, 1);

    chain->upsample->inputs.source = chain->source;
    chain->ladder->inputs.source = chain->upsample->outputs.main;
    chain->downsample->inputs.source = chain->ladder->outputs.main;
    chain->out = chain->downsample->outputs.main;
}

static void newLadderChain(struct ladderChain* chain,
    const struct sig_OversamplingDesign* design, size_t blockSize,
    float resonance) {
    chain->audioSettings = sig_AudioSettings_new(&allocator);
    chain->audioSettings->blockSize = blockSize;
    chain->context = sig_SignalContext_new(&allocator, chain->audioSettings);
    chain->source = sig_AudioBlock_newSilent(&allocator,
        chain->audioSettings);
    chain->region = NULL;

    if (design == NULL) {
        chain->ladder = sig_dsp_Ladder_new(&allocator, chain->context);
        chain->ladder->inputs.source = chain->source;
        chain->out = chain->ladder->outputs.main;
    } else {
        newLadderRegion(chain, design);
    }

    struct sig_AudioSettings* ladderSettings =
        chain->ladder->signal.audioSettings;
    chain->frequency = sig_AudioBlock_newWithValue(&allocator,
        ladderSettings, LADDER_FREQUENCY);
    chain->resonance = sig_AudioBlock_newWithValue(&allocator,
        ladderSettings, resonance);
    chain->ladder->inputs.frequency = chain->frequency;
    chain->ladder->inputs.resonance = chain->resonance;
}

static void destroyLadderChain(struct ladderChain* chain) {
    sig_AudioBlock_destroy(&allocator, chain->resonance);
    sig_AudioBlock_destroy(&allocator, chain->frequency);
    sig_dsp_Ladder_destroy(&allocator, chain->ladder);

    if (chain->region != NULL) {
        sig_dsp_Downsample_destroy(&allocator, chain->downsample);
        sig_dsp_Upsample_destroy(&allocator, chain->upsample);
        sig_SignalContext_destroyOversampled(&allocator, chain->region);
    }

    sig_AudioBlock_destroy(&allocator, chain->source);
    sig_SignalContext_destroy(&allocator, chain->context);
    sig_AudioSettings_destroy(&allocator, chain->audioSettings);
}

static void resetLadderChain(struct ladderChain* chain) {
    sig_filter_Ladder_init(&chain->ladder->state,
        chain->ladder->state.interpolation);
    chain->ladder->previousFrequency = -1.0f;

    if (chain->region != NULL) {
        sig_Upsampler_init(chain->upsample->upsampler);
        sig_Downsampler_init(chain->downsample->downsampler);
    }
}

static void generateLadderChain(struct ladderChain* chain) {
    if (chain->region != NULL) {
        sig_dsp_Upsample_generate(chain->upsample);
    }

    sig_dsp_Ladder_generate(chain->ladder);

    if (chain->region != NULL) {
        sig_dsp_Downsample_generate(chain->downsample);
    }
}

static void processWithLadderChain(void* userData, const float* in,
    size_t length, float* out) {
    struct ladderChain* chain = (struct ladderChain*) userData;
    const size_t blockSize = chain->audioSettings->blockSize;
    resetLadderChain(chain);

    for (size_t n = 0; n < length; n += blockSize) {
        for (size_t i = 0; i < blockSize; i++) {
            FLOAT_ARRAY(chain->source)[i] = in[n + i];
        }

        generateLadderChain(chain);

        for (size_t i = 0; i < blockSize; i++) {
            out[n + i] = FLOAT_ARRAY(chain->out)[i];
        }
    }
}

static uint32_t timeLadderChain(struct ladderChain* chain) {
    const size_t blockSize = chain->audioSettings->blockSize;
    const uint32_t numBlocks = (uint32_t) (TIMING_REPETITIONS *
        TIMING_SIGNAL_LENGTH / blockSize);
    fillWithTone(FLOAT_ARRAY(chain->source), blockSize, 107,
        MEASUREMENT_WINDOW_LENGTH);
    resetLadderChain(chain);

    const uint32_t start = microseconds();
    for (uint32_t i = 0; i < numBlocks; i++) {
        generateLadderChain(chain);
    }
    const uint32_t elapsed = microseconds() - start;

    return (uint32_t) ((uint64_t) elapsed * 1000 / numBlocks);
}

#define NUM_LADDER_CHAINS (NUM_OVERSAMPLING_DESIGNS + 1)

static const char* const ladderChainNames[NUM_LADDER_CHAINS] = {
    "4 built-in steps",
    "1 step in a 4x fir60 region",
    "1 step in a 4x fir90 region",
    "1 step in a 4x iir60 region",
    "1 step in a 4x iir90 region"
};

static const struct sig_OversamplingDesign* ladderChainDesign(
    size_t chainIdx) {
    return chainIdx == 0 ? NULL : oversamplingDesigns[chainIdx - 1];
}

static char ladderMessage[112];

static const char* ladderAliasMessage(size_t chainIdx,
    const struct ladderCondition* condition, double alias) {
    snprintf(ladderMessage, sizeof(ladderMessage),
        "Ladder with %s, resonance %.1f, amplitude %.1f: worst alias %.6f dB",
        ladderChainNames[chainIdx], (double) condition->resonance,
        (double) condition->amplitude, alias);

    return ladderMessage;
}

static double measureLadderAlias(size_t chainIdx,
    const struct ladderCondition* condition) {
    newLadderChain(&ladderChain, ladderChainDesign(chainIdx),
        MEASUREMENT_BLOCK_SIZE, condition->resonance);
    double alias = measureProcessorAliasSweep(processWithLadderChain,
        &ladderChain, condition->amplitude, measurementInput,
        measurementOutput);
    destroyLadderChain(&ladderChain);

    return alias;
}

static void test_sig_dsp_Ladder_regionAlias(void) {
    for (size_t i = 0; i < NUM_LADDER_CONDITIONS; i++) {
        const struct ladderCondition* condition = &ladderConditions[i];
        double builtInAlias = 0.0;

        for (size_t j = 0; j < NUM_LADDER_CHAINS; j++) {
            double alias = measureLadderAlias(j, condition);
            const char* message = ladderAliasMessage(j, condition, alias);

            if (j == 0) {
                builtInAlias = alias;
                TEST_ASSERT_TRUE_MESSAGE(alias < 0.0, message);
            } else {
                TEST_ASSERT_TRUE_MESSAGE(alias < builtInAlias, message);
            }
            TEST_MESSAGE(message);
        }
    }
}

static void test_sig_dsp_Ladder_regionTime(void) {
    for (size_t i = 0; i < NUM_LADDER_CHAINS; i++) {
        newLadderChain(&ladderChain, ladderChainDesign(i),
            TIMING_ESTIMATE_BLOCK_SIZE, ladderConditions[0].resonance);
        uint32_t time = timeLadderChain(&ladderChain);
        destroyLadderChain(&ladderChain);

        snprintf(ladderMessage, sizeof(ladderMessage),
            "Ladder with %s: %lu ns per block of %u", ladderChainNames[i],
            (unsigned long) time, (unsigned int) TIMING_ESTIMATE_BLOCK_SIZE);
        TEST_ASSERT_GREATER_THAN_UINT32_MESSAGE(0, time, ladderMessage);
        TEST_MESSAGE(ladderMessage);
    }
}

void tickClock_init(struct tickClock* self, uint32_t tick) {
    self->lastTick = tick;
    self->elapsedTicks = 0;
}

uint32_t tickClock_read(struct tickClock* self, uint32_t tick,
    uint32_t ticksPerMicrosecond) {
    // An unsigned difference is correct across the timer's wrap.
    self->elapsedTicks += (uint32_t) (tick - self->lastTick);
    self->lastTick = tick;

    return (uint32_t) (self->elapsedTicks / ticksPerMicrosecond);
}

static void test_tickClock_read_continuesAcrossTimerWrap(void) {
    // The timer counts 240 ticks in a microsecond
    // and wraps around every 17.9 seconds.
    const uint32_t ticksPerMicrosecond = 240;
    const uint32_t step = 0x40000000;
    struct tickClock clock;
    uint32_t tick = 0xFFFFFF00;
    tickClock_init(&clock, tick);

    TEST_ASSERT_EQUAL_UINT32(0, tickClock_read(&clock, tick,
        ticksPerMicrosecond));

    // This reading follows the timer's first wrap.
    tick += 10 * ticksPerMicrosecond;
    TEST_ASSERT_EQUAL_UINT32(10, tickClock_read(&clock, tick,
        ticksPerMicrosecond));

    // Five more steps add more ticks than the timer has counted before it
    // wraps around.
    for (size_t i = 0; i < 5; i++) {
        tick += step;
        tickClock_read(&clock, tick, ticksPerMicrosecond);
    }

    TEST_ASSERT_EQUAL_UINT32(
        (uint32_t) ((5 * (uint64_t) step + 2400) / ticksPerMicrosecond),
        tickClock_read(&clock, tick, ticksPerMicrosecond));
}

int runOversamplingOnDeviceTests(microsecondClock clock) {
    microseconds = clock;

    UNITY_BEGIN();

    RUN_TEST(test_tickClock_read_continuesAcrossTimerWrap);
    RUN_TEST(test_sig_Oversampler_passbandRipple);
    RUN_TEST(test_sig_Oversampler_latency);
    RUN_TEST(test_sig_Oversampler_aliasSweep);
    RUN_TEST(test_sig_Oversampler_roundTripTime);
    RUN_TEST(test_sig_dsp_Ladder_regionAlias);
    RUN_TEST(test_sig_dsp_Ladder_regionTime);

    return UNITY_END();
}
