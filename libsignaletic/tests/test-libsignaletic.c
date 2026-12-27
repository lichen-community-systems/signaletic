#include <math.h>
#include <unity.h>
#include <tlsf.h>
#include <libsignaletic.h>
#include <buffer-test-utils.h>

#define FLOAT_EPSILON powf(2, -23)
#define HEAP_SIZE 26214400 // 25 MB
#define BLOCK_SIZE 64

uint8_t heapMemory[HEAP_SIZE];

struct sig_AllocatorHeap heap = {
    .length = HEAP_SIZE,
    .memory = (void*) heapMemory
};

struct sig_Allocator allocator = {
    .impl = &sig_TLSFAllocatorImpl,
    .heap = &heap
};

struct sig_AudioSettings mono441kAudioSettings = {
    .blockSize = BLOCK_SIZE,
    .numChannels = 1,
    .sampleRate = 44100.0
};

struct sig_AudioSettings* audioSettings;
struct sig_SignalContext* context;

void setUp(void) {
    allocator.impl->init(&allocator);
    audioSettings = sig_AudioSettings_new(&allocator);
    context = sig_SignalContext_new(&allocator, audioSettings);
}

void tearDown(void) {
    sig_AudioSettings_destroy(&allocator, audioSettings);
    sig_SignalContext_destroy(&allocator, context);
}

void test_sig_flooredfmodf(void) {
    TEST_ASSERT_EQUAL_FLOAT(0.7f, sig_flooredfmodf(-0.3f, 1.0f));
    TEST_ASSERT_EQUAL_FLOAT(0.5f, sig_flooredfmodf(-1.5f, 1.0f));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, sig_flooredfmodf(-2.0f, 1.0f));
    TEST_ASSERT_EQUAL_FLOAT(0.3f, sig_flooredfmodf(0.3f, 1.0f));
    TEST_ASSERT_EQUAL_FLOAT(0.8f, sig_flooredfmodf(1.8f, 1.0f));
}

void test_sig_fastMod1f(void) {
    TEST_ASSERT_EQUAL_FLOAT(0.7f, sig_fastMod1f(-0.3f));
    TEST_ASSERT_EQUAL_FLOAT(0.5f, sig_fastMod1f(-1.5f));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, sig_fastMod1f(-2.0f));
    TEST_ASSERT_EQUAL_FLOAT(0.3f, sig_fastMod1f(0.3f));
    TEST_ASSERT_EQUAL_FLOAT(0.8f, sig_fastMod1f(1.8f));
}

void test_sig_fastMod1f_staysBelowOne(void) {
    // Adding 1.0 to a tiny negative value would round up to 1.0.
    float wrapped = sig_fastMod1f(-1.0e-9f);
    TEST_ASSERT_TRUE(wrapped < 1.0f);
    TEST_ASSERT_TRUE(wrapped >= 0.0f);
}

void test_sig_clamp(void) {
    // Value within range.
    TEST_ASSERT_EQUAL_FLOAT(0.5f, sig_clamp(0.5f, -1.0f, 1.0f));

    // Too small.
    TEST_ASSERT_EQUAL_FLOAT(-1.0f, sig_clamp(-2.0f, -1.0f, 1.0f));

    // Too big.
    TEST_ASSERT_EQUAL_FLOAT(1.0f, sig_clamp(2.0f, -1.0f, 1.0f));

    // Equal to min.
    TEST_ASSERT_EQUAL_FLOAT(-1.0f, sig_clamp(-1.0f, -1.0f, 1.0f));

    // Equal to max.
    TEST_ASSERT_EQUAL_FLOAT(1.0f, sig_clamp(1.0f, -1.0f, 1.0f));

    // Negative range
    TEST_ASSERT_EQUAL_FLOAT(-0.5f, sig_clamp(-0.5f, -1.0f, 0.0f));

    // Negative value in a positive-only range
    TEST_ASSERT_EQUAL_FLOAT(0.0f, sig_clamp(-0.5f, 0.0f, 1.0f));

    // Min equals max.
    TEST_ASSERT_EQUAL_FLOAT(3.0f, sig_clamp(100.0f, 3.0f, 3.0f));
}

void test_sig_linearMap_zeroSourceRange(void) {
    // If the source range's length is zero, linearMap should return toMin.
    TEST_ASSERT_EQUAL_FLOAT(7.0f,
        sig_linearMap(100.0f, 3.0f, 3.0f, 7.0f, 42.0f));
    TEST_ASSERT_EQUAL_FLOAT(7.0f,
        sig_linearMap(3.0f, 3.0f, 3.0f, 7.0f, 42.0f));
    TEST_ASSERT_EQUAL_FLOAT(7.0f,
        sig_linearMap(-1000.0f, 3.0f, 3.0f, 7.0f, 42.0f));
}

void test_sig_linearMap_zeroTargetRange(void) {
    // Mapping to a zero-length target range should return toMin.
    TEST_ASSERT_EQUAL_FLOAT(5.0f,
        sig_linearMap(0.0f, 0.0f, 1.0f, 5.0f, 5.0f));
    TEST_ASSERT_EQUAL_FLOAT(5.0f,
        sig_linearMap(0.5f, 0.0f, 1.0f, 5.0f, 5.0f));
    TEST_ASSERT_EQUAL_FLOAT(5.0f,
        sig_linearMap(1.0f, 0.0f, 1.0f, 5.0f, 5.0f));
}

void test_sig_linearMap_identity(void) {
    // [0, 1] -> [0, 1] is an identity transform.
    TEST_ASSERT_EQUAL_FLOAT(0.0f,
        sig_linearMap(0.0f, 0.0f, 1.0f, 0.0f, 1.0f));
    TEST_ASSERT_EQUAL_FLOAT(0.5f,
        sig_linearMap(0.5f, 0.0f, 1.0f, 0.0f, 1.0f));
    TEST_ASSERT_EQUAL_FLOAT(1.0f,
        sig_linearMap(1.0f, 0.0f, 1.0f, 0.0f, 1.0f));
}

void test_sig_linearMap_scaling(void) {
    // Map [0, 1] -> [0, 100].
    TEST_ASSERT_EQUAL_FLOAT(0.0f,
        sig_linearMap(0.0f, 0.0f, 1.0f, 0.0f, 100.0f));
    TEST_ASSERT_EQUAL_FLOAT(50.0f,
        sig_linearMap(0.5f, 0.0f, 1.0f, 0.0f, 100.0f));
    TEST_ASSERT_EQUAL_FLOAT(100.0f,
        sig_linearMap(1.0f, 0.0f, 1.0f, 0.0f, 100.0f));
}

void test_sig_linearMap_offset(void) {
    // Map [0, 1] -> [10, 20].
    TEST_ASSERT_EQUAL_FLOAT(10.0f,
        sig_linearMap(0.0f, 0.0f, 1.0f, 10.0f, 20.0f));
    TEST_ASSERT_EQUAL_FLOAT(15.0f,
        sig_linearMap(0.5f, 0.0f, 1.0f, 10.0f, 20.0f));
    TEST_ASSERT_EQUAL_FLOAT(20.0f,
        sig_linearMap(1.0f, 0.0f, 1.0f, 10.0f, 20.0f));
}

void test_sig_linearMap_inverted(void) {
    // Map [0, 1] -> [1, 0] (descending target range).
    TEST_ASSERT_EQUAL_FLOAT(1.0f,
        sig_linearMap(0.0f, 0.0f, 1.0f, 1.0f, 0.0f));
    TEST_ASSERT_EQUAL_FLOAT(0.5f,
        sig_linearMap(0.5f, 0.0f, 1.0f, 1.0f, 0.0f));
    TEST_ASSERT_EQUAL_FLOAT(0.0f,
        sig_linearMap(1.0f, 0.0f, 1.0f, 1.0f, 0.0f));
}

void test_sig_linearMap_negativeRange(void) {
    // Map [-1, 1] -> [0, 10].
    TEST_ASSERT_EQUAL_FLOAT(0.0f,
        sig_linearMap(-1.0f, -1.0f, 1.0f, 0.0f, 10.0f));
    TEST_ASSERT_EQUAL_FLOAT(5.0f,
        sig_linearMap(0.0f, -1.0f, 1.0f, 0.0f, 10.0f));
    TEST_ASSERT_EQUAL_FLOAT(10.0f,
        sig_linearMap(1.0f, -1.0f, 1.0f, 0.0f, 10.0f));
}

void test_sig_linearMap_bothNegative(void) {
    // Map [-5, -1] -> [-10, -4].
    TEST_ASSERT_EQUAL_FLOAT(-10.0f,
        sig_linearMap(-5.0f, -5.0f, -1.0f, -10.0f, -4.0f));
    TEST_ASSERT_EQUAL_FLOAT(-7.0f,
        sig_linearMap(-3.0f, -5.0f, -1.0f, -10.0f, -4.0f));
    TEST_ASSERT_EQUAL_FLOAT(-4.0f,
        sig_linearMap(-1.0f, -5.0f, -1.0f, -10.0f, -4.0f));
}

void test_sig_linearMap_clampedBelow(void) {
    // Value below fromMin should clamp to toMin.
    TEST_ASSERT_EQUAL_FLOAT(10.0f,
        sig_linearMap(-10.0f, 0.0f, 1.0f, 10.0f, 20.0f));
    TEST_ASSERT_EQUAL_FLOAT(10.0f,
        sig_linearMap(-1.0f, 0.0f, 1.0f, 10.0f, 20.0f));
}

void test_sig_linearMap_clampedAbove(void) {
    // Value above fromMax should clamp to toMax.
    TEST_ASSERT_EQUAL_FLOAT(20.0f,
        sig_linearMap(2.0f, 0.0f, 1.0f, 10.0f, 20.0f));
    TEST_ASSERT_EQUAL_FLOAT(20.0f,
        sig_linearMap(100.0f, 0.0f, 1.0f, 10.0f, 20.0f));
}

void test_sig_unipolarToUint12(void) {
    TEST_ASSERT_EQUAL_UINT16(2047, sig_unipolarToUint12(0.5f));
    TEST_ASSERT_EQUAL_UINT16(0, sig_unipolarToUint12(0.0f));
    TEST_ASSERT_EQUAL_UINT16(4095, sig_unipolarToUint12(1.0f));
}

void test_sig_bipolarToUint12(void) {
    TEST_ASSERT_EQUAL_UINT16(4095, sig_bipolarToUint12(1.0f));
    TEST_ASSERT_EQUAL_UINT16(3071, sig_bipolarToUint12(0.5f));
    TEST_ASSERT_EQUAL_UINT16(2047, sig_bipolarToUint12(0.0f));
    TEST_ASSERT_EQUAL_UINT16(1023, sig_bipolarToUint12(-0.5f));
    TEST_ASSERT_EQUAL_UINT16(0, sig_bipolarToUint12(-1.0f));
}

void test_sig_bipolarToInvUint12(void) {
    TEST_ASSERT_EQUAL_UINT16(0, sig_bipolarToInvUint12(1.0f));
    TEST_ASSERT_EQUAL_UINT16(1023, sig_bipolarToInvUint12(0.5f));
    TEST_ASSERT_EQUAL_UINT16(2047, sig_bipolarToInvUint12(0.0f));
    TEST_ASSERT_EQUAL_UINT16(3071, sig_bipolarToInvUint12(-0.5f));
    TEST_ASSERT_EQUAL_UINT16(4095, sig_bipolarToInvUint12(-1.0f));
}

void test_sig_randf(void) {
    size_t numSamples = 8192;

    // Values should be within 0.0 to 1.0
    struct sig_Buffer* firstRun = sig_Buffer_new(&allocator,
        numSamples);
    sig_Buffer_fill(firstRun, sig_randomFill);
    testAssertBufferValuesInRange(firstRun->samples, numSamples,
        0.0f, 1.0f);

    // Consecutive runs should contain different values.
    struct sig_Buffer* secondRun = sig_Buffer_new(&allocator,
        numSamples);
    sig_Buffer_fill(secondRun, sig_randomFill);
    testAssertBuffersNotEqual(firstRun->samples, secondRun->samples,
        numSamples);

    // Using the same seed for each run
    // should produce identical results.
    struct sig_Buffer* thirdRun = sig_Buffer_new(&allocator,
        numSamples);
    struct sig_Buffer* fourthRun = sig_Buffer_new(&allocator,
        numSamples);
    sig_randf_seed(1);
    sig_Buffer_fill(thirdRun, sig_randomFill);

    sig_randf_seed(1);
    sig_Buffer_fill(fourthRun, sig_randomFill);
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(thirdRun->samples,
        fourthRun->samples, numSamples);
}

void test_sig_randf_seed(void) {
    // The precomputed static state behind sig_randf must match a fresh
    // seed of 1, so the Option B initializer can never drift out of
    // sync with sig_Random_seed.
    struct sig_Random expected;
    sig_Random_seed(&expected, 1);

    sig_randf_seed(1);
    for (size_t i = 0; i < 16; i++) {
        // Store values in local variables because
        // Unity's TEST_ASSERT_EQUAL_FLOAT evaluates its
        // expected argument twice.
        float expectedValue = sig_Random_generate(&expected);
        float actualValue = sig_randf();
        TEST_ASSERT_EQUAL_FLOAT(expectedValue, actualValue);
    }
}

void test_sig_Random_withinRange(void) {
    size_t numSamples = 8192;
    struct sig_Random rng;
    sig_Random_init(&rng, 42);

    // All values should be between 0.0 and 1.0, inclusive.
    int32_t failureIdx = -1;
    for (int32_t i = 0; i < numSamples; i++) {
        float value = sig_Random_generate(&rng);
        if (value < 0.0f || value > 1.0f) {
            failureIdx = i;
            break;
        }
    }

    TEST_ASSERT_EQUAL_INT32_MESSAGE(-1, failureIdx,
        "Value at index was not within [0.0, 1.0].");
}

void test_sig_Random_mean(void) {
    size_t numSamples = 32768;
    struct sig_Random rng;
    sig_Random_init(&rng, 42);

    // The mean of a uniform generator between 0.0 and 1.0 should
    // be approximately 0.5.
    double sum = 0.0;
    for (size_t i = 0; i < numSamples; i++) {
        sum += (double) sig_Random_generate(&rng);
    }
    float mean = (float) (sum / (double) numSamples);

    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.01f, 0.5f, mean,
        "The mean of many random values should be approximately 0.5");
}

void test_sig_Random_reproducibility(void) {
    size_t numSamples = 1024;

    // Two generators seeded identically should produce
    // the exact same sequences.
    struct sig_Random* first = sig_Random_new(&allocator, 99);
    struct sig_Random* second = sig_Random_new(&allocator, 99);
    for (size_t i = 0; i < numSamples; i++) {
        uint32_t firstValue = sig_Random_nextU32(first);
        uint32_t secondValue = sig_Random_nextU32(second);
        TEST_ASSERT_EQUAL_HEX32(firstValue, secondValue);
    }
    sig_Random_destroy(&allocator, first);
    sig_Random_destroy(&allocator, second);

    // Re-seeding a generator mid-stream restarts
    // the sequence, confirming that the same seed
    // will reproduce the sequence.
    struct sig_Random* roving = sig_Random_new(&allocator, 7);
    uint32_t reference[16];
    for (size_t i = 0; i < 16; i++) {
        reference[i] = sig_Random_nextU32(roving);
    }
    for (size_t i = 0; i < 100; i++) {
        sig_Random_nextU32(roving);
    }
    sig_Random_seed(roving, 7);
    for (size_t i = 0; i < 16; i++) {
        uint32_t value = sig_Random_nextU32(roving);
        TEST_ASSERT_EQUAL_HEX32(reference[i], value);
    }
    sig_Random_destroy(&allocator, roving);
}

void test_sig_Random_independence(void) {
    size_t numSamples = 256;
    uint32_t referenceA[256];
    uint32_t referenceB[256];

    // Capture each generator's sequence in isolation.
    struct sig_Random* soloA = sig_Random_new(&allocator, 11);
    for (size_t i = 0; i < numSamples; i++) {
        referenceA[i] = sig_Random_nextU32(soloA);
    }
    sig_Random_destroy(&allocator, soloA);

    struct sig_Random* soloB = sig_Random_new(&allocator, 22);
    for (size_t i = 0; i < numSamples; i++) {
        referenceB[i] = sig_Random_nextU32(soloB);
    }
    sig_Random_destroy(&allocator, soloB);

    // sig_Random instances should to be isolated from each other.
    // Confirm this by generating interleaving numbers,
    // and the sequence should be as expected.
    struct sig_Random* a = sig_Random_new(&allocator, 11);
    struct sig_Random* b = sig_Random_new(&allocator, 22);
    for (size_t i = 0; i < numSamples; i++) {
        uint32_t aValue = sig_Random_nextU32(a);
        uint32_t bValue = sig_Random_nextU32(b);
        TEST_ASSERT_EQUAL_HEX32(referenceA[i], aValue);
        TEST_ASSERT_EQUAL_HEX32(referenceB[i], bValue);
    }
    sig_Random_destroy(&allocator, a);
    sig_Random_destroy(&allocator, b);
}

void test_sig_midiToFreq(void) {
    // 69 A 440
    float actual = sig_midiToFreq(69.0f);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(FLOAT_EPSILON, 440.0f, actual,
        "MIDI A4 should be 440 Hz");

    // 60 Middle C 261.63
    actual = sig_midiToFreq(60.0f);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.005, sig_FREQ_C4, actual,
        "MIDI C3 should be 261.63 Hz");

    // MIDI 0
    actual = sig_midiToFreq(0.0f);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.005, 8.176f, actual,
        "MIDI 0 should be 8.18 Hz");

    // Quarter tone
    actual = sig_midiToFreq(60.5f);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.005, 269.29f, actual,
        "A quarter tone above C3 should be 269.29 Hz");

    // Negative MIDI note numbers should return viable frequencies.
    actual = sig_midiToFreq(-60.0f);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.005, 0.2555, actual,
        "A negative MIDI number should return a negative frequency.");
}

void test_sig_freqToMidi(void) {
    // 69 A 440
    float actual = sig_freqToMidi(440.0f);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(FLOAT_EPSILON, 69.0f, actual,
        "MIDI A4 should be 440 Hz");

    // 60 Middle C 261.63
    actual = sig_freqToMidi(sig_FREQ_C4);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.005f, 60.0f, actual,
        "MIDI C3 should be 261.63 Hz");

    // MIDI 0
    actual = sig_freqToMidi(8.176f);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.005f, 0.0f, actual,
        "MIDI 0 should be 8.18 Hz");

    // Quarter tone
    actual = sig_freqToMidi(269.29f);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.005f, 60.5f, actual,
        "A quarter tone above C3 should be 269.29 Hz");

    // Negative MIDI note numbers should return viable frequencies.
    actual = sig_freqToMidi(0.2555f);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.005f, -60.0f, actual,
        "A negative MIDI number should return a negative frequency.");
}

void test_sig_sig_linearToFreq(void) {
    // 0.0f - 0V - Middle C4 - 261.626
    float actual = sig_linearToFreq(0.0f, sig_FREQ_C4);
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(sig_FREQ_C4, actual,
        "0.0f should be middle C 261.626 Hz");

    // 0.75f - 0.75V - A4 440
    actual = sig_linearToFreq(0.75f, sig_FREQ_C4);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.001f, 440.0f, actual,
        "3/4 of a volt should be 440 Hz");

    // 2.5V - F#6 - 1479.98
    actual = sig_linearToFreq(2.5f, sig_FREQ_C4);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.005, 1479.98f, actual,
        "2.5V should be F#5 739.99 Hz");

    // -1.25 - A2 - 110 Hz
    actual = sig_linearToFreq(-1.25f, sig_FREQ_C4);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.005, 110.0f, actual,
        "-1.25V should be A2 110 Hz");

}

void test_sig_sig_freqToLinear(void) {
    // 0.0f - 0V - Middle C4 - 261.626 - 20Vpp
    float actual = sig_freqToLinear(sig_FREQ_C4, sig_FREQ_C4);
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(0.0f, actual,
        "0.0f should be middle C 261.626 Hz");

    // 0.75f - 0.75V - A4 440 - 1Vpp
    actual = sig_freqToLinear(440.0f, sig_FREQ_C4);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.001f, 0.75f, actual,
        "3/4 of a volt should be 440 Hz");

    // 2.5V - F#6 - 1479.98 - 10Vpp
    actual = sig_freqToLinear(1479.98f, sig_FREQ_C4);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.005, 2.5f, actual,
        "2.5V should be F#5 739.99 Hz");

    // -1.25 - A2 - 110 Hz
    actual = sig_freqToLinear(110.0f, sig_FREQ_C4);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.005, -1.25f, actual,
        "-1.25V should be A2 110 Hz");
}

void test_sig_fillWithValue(void) {
    float actual[BLOCK_SIZE];
    float expected[BLOCK_SIZE];
    for (size_t i = 0; i < BLOCK_SIZE; i++) {
        expected[i] = 440.4f;
    };

    sig_fillWithValue(actual, BLOCK_SIZE, 440.4f);
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(expected, actual, BLOCK_SIZE);
}

void test_sig_fillWithSilence(void) {
    float buffer[16];
    sig_fillWithSilence(buffer, 16);
    testAssertBufferIsSilent(&allocator, buffer, 16);
}

void test_sig_AudioSettings_new(void) {
    struct sig_AudioSettings* s = sig_AudioSettings_new(&allocator);

    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(sig_DEFAULT_AUDIOSETTINGS.sampleRate,
        s->sampleRate, "The sample rate should be set to the default.");

    TEST_ASSERT_EQUAL_size_t_MESSAGE(sig_DEFAULT_AUDIOSETTINGS.numChannels,
        s->numChannels, "The channels should be set to the default.");

    TEST_ASSERT_EQUAL_size_t_MESSAGE(sig_DEFAULT_AUDIOSETTINGS.blockSize,
        s->blockSize, "The block size should be set to the default.");

    sig_AudioSettings_destroy(&allocator, s);
}

void test_sig_MALLOC_acceptsAddressOfAllocator(void) {
    struct sig_osc_Oscillator* oscillator = sig_MALLOC(&allocator,
        struct sig_osc_Oscillator);
    TEST_ASSERT_NOT_NULL(oscillator);
    allocator.impl->free(&allocator, oscillator);
}

void test_sig_samplesToSeconds(void) {
    struct sig_AudioSettings* s = sig_AudioSettings_new(&allocator);

    size_t expected = 48000;
    size_t actual = sig_secondsToSamples(s, 1.0f);
    TEST_ASSERT_EQUAL_size_t_MESSAGE(expected, actual,
        "One second should be the same as the sample rate.");

    expected = 16000;
    actual = sig_secondsToSamples(s, 1.0f/3.0f);
    TEST_ASSERT_EQUAL_size_t_MESSAGE(expected, actual,
        "Even division of sample rate should as expected.");

    // Fractional samples should be rounded: 1/7" = 6857.142857142857143 samps
    expected = 6857;
    actual = sig_secondsToSamples(s, 1.0f/7.0f);
    TEST_ASSERT_EQUAL_size_t_MESSAGE(expected, actual,
        "Fractional samples < 0.5 should be rounded down.");

    // 1/11" = 4363.636363636363757 samps
    expected = 4364;
    actual = sig_secondsToSamples(s, 1.0f/11.0f);
    TEST_ASSERT_EQUAL_size_t_MESSAGE(expected, actual,
        "Fractional samples >= 0.5 should be rounded up.");
}

void test_sig_Audio_Block_newWithValue_testForValue(
    struct sig_Allocator* localAlloc,
    struct sig_AudioSettings* customSettings,
    float value) {
    float* actual = sig_AudioBlock_newWithValue(localAlloc,
        customSettings, value);
    testAssertBufferContainsValueOnly(&allocator, value, actual,
        customSettings->blockSize);
    sig_AudioBlock_destroy(localAlloc, actual);
}

void test_sig_AudioBlock_newWithValue(void) {
    // Note: This "heap" is actually stored here on the stack,
    // so it needs to stay small, or else has to be moved
    // onto the program's heap. It's here now so that this test
    // is more self-contained.
    char customMemory[32768];
    struct sig_AllocatorHeap customHeap = {
        .length = 32768,
        .memory = customMemory
    };
    struct sig_Allocator localAlloc = {
        .impl = &sig_TLSFAllocatorImpl,
        .heap = &customHeap
    };

    localAlloc.impl->init(&localAlloc);

    struct sig_AudioSettings* customSettings =
        sig_AudioSettings_new(&localAlloc);

    test_sig_Audio_Block_newWithValue_testForValue(&localAlloc,
        customSettings, 440.0);
    test_sig_Audio_Block_newWithValue_testForValue(&localAlloc,
        customSettings, 0.0);
    test_sig_Audio_Block_newWithValue_testForValue(&localAlloc,
        customSettings, 1.0);
    test_sig_Audio_Block_newWithValue_testForValue(&localAlloc,
        customSettings, 0.0);

    sig_AudioSettings_destroy(&localAlloc, customSettings);
}

void test_sig_interpolate_linear_wrapsAtEnd(void) {
    // The table is the first four samples. The rest of the array
    // contains recognizable values that would be returned if the
    // implementation reads past the end.
    float samples[8] = {
        0.0f, 1.0f, 2.0f, 3.0f, 100.0f, 100.0f, 100.0f, 100.0f
    };
    size_t length = 4;

    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 3.0f,
        sig_interpolate_linear(3.0f, samples, length));

    // Between the last sample and the first.
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.5f,
        sig_interpolate_linear(3.5f, samples, length));

    // Exactly at the end of the table, which is the start of the next cycle.
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
        sig_interpolate_linear(4.0f, samples, length));
}

void test_sig_osc_Oscillator_normalizedPhase(void) {
    TEST_ASSERT_EQUAL_FLOAT(0.0f, sig_osc_Oscillator_normalizedPhase(0));
    TEST_ASSERT_EQUAL_FLOAT(0.25f,
        sig_osc_Oscillator_normalizedPhase(0x40000000));
    TEST_ASSERT_EQUAL_FLOAT(0.5f,
        sig_osc_Oscillator_normalizedPhase(0x80000000));
    TEST_ASSERT_EQUAL_FLOAT(0.75f,
        sig_osc_Oscillator_normalizedPhase(0xC0000000));

    // Converting all 32 bits of the largest value to a float would round up to
    // 1.0.
    float last = sig_osc_Oscillator_normalizedPhase(0xFFFFFFFF);
    TEST_ASSERT_TRUE(last < 1.0f);
    TEST_ASSERT_TRUE(last > 0.9999999f);
}

void test_sig_osc_Oscillator_phaseIncrement(void) {
    TEST_ASSERT_EQUAL_UINT32(0, sig_osc_Oscillator_phaseIncrement(0.0f));
    TEST_ASSERT_EQUAL_UINT32(0x40000000,
        sig_osc_Oscillator_phaseIncrement(0.25f));
    TEST_ASSERT_EQUAL_UINT32(0x00010000,
        sig_osc_Oscillator_phaseIncrement(1.0f / 65536.0f));

    // Backward movements work by overflowing the accumulator.
    TEST_ASSERT_EQUAL_UINT32(0xC0000000,
        sig_osc_Oscillator_phaseIncrement(-0.25f));
    TEST_ASSERT_EQUAL_UINT32(0xFFFF0000,
        sig_osc_Oscillator_phaseIncrement(-1.0f / 65536.0f));

    // Whole cycles are ignored.
    TEST_ASSERT_EQUAL_UINT32(0, sig_osc_Oscillator_phaseIncrement(3.0f));
    TEST_ASSERT_EQUAL_UINT32(0x40000000,
        sig_osc_Oscillator_phaseIncrement(1.25f));
    TEST_ASSERT_EQUAL_UINT32(0xC0000000,
        sig_osc_Oscillator_phaseIncrement(-2.25f));
    TEST_ASSERT_EQUAL_UINT32(0x40000000,
        sig_osc_Oscillator_phaseIncrement(1000000.25f));

    // Half a cycle forward and half a cycle backward are the same.
    TEST_ASSERT_EQUAL_UINT32(0x80000000,
        sig_osc_Oscillator_phaseIncrement(0.5f));
    TEST_ASSERT_EQUAL_UINT32(0x80000000,
        sig_osc_Oscillator_phaseIncrement(-0.5f));
    TEST_ASSERT_EQUAL_UINT32(0x80000000,
        sig_osc_Oscillator_phaseIncrement(2.5f));

    // Invalid values don't move the phase.
    TEST_ASSERT_EQUAL_UINT32(0, sig_osc_Oscillator_phaseIncrement(NAN));
    TEST_ASSERT_EQUAL_UINT32(0, sig_osc_Oscillator_phaseIncrement(INFINITY));
    TEST_ASSERT_EQUAL_UINT32(0,
        sig_osc_Oscillator_phaseIncrement(-INFINITY));
}

void test_sig_osc_Wavetable_negativePhaseStaysWithinTable(void) {
    // The table is the first four samples. The rest of the array
    // contains recognizable values that would be returned if the
    // implementation reads past the end.
    float samples[8] = {
        5.0f, 5.0f, 5.0f, 5.0f, 100.0f, 100.0f, 100.0f, 100.0f
    };
    struct sig_Buffer table = {
        .length = 4,
        .samples = samples
    };
    struct sig_osc_Wavetable osc;
    sig_osc_Wavetable_init(&osc, &table);
    float eoc = 0.0f;

    // Phase modulation can produce a phase slightly below zero.
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 5.0f,
        sig_osc_Wavetable_generate(&osc, 0.0f, -1.0e-9f, 44100.0f, &eoc));
}

void test_sig_FFT_forward(void) {
    size_t length = 64;
    struct sig_FFT* fft = sig_FFT_new(&allocator, length, NULL);
    float_array_ptr real = sig_samples_new(&allocator, length);
    float_array_ptr imaginary = sig_samples_new(&allocator, length);
    for (size_t n = 0; n < length; n++) {
        float t = sig_TWOPI * (float) n / (float) length;
        FLOAT_ARRAY(real)[n] = 0.1f + 0.5f * cosf(3.0f * t) +
            0.25f * sinf(5.0f * t);
        FLOAT_ARRAY(imaginary)[n] = 0.0f;
    }

    sig_FFT_forward(fft, real, imaginary);

    // Component appears in their own bins, scaled by length. Cosine
    // and sine are split between positive and negative frequencies.
    float half = (float) length / 2.0f;
    for (size_t k = 0; k < length; k++) {
        float expectedReal = 0.0f;
        float expectedImaginary = 0.0f;
        if (k == 0) {
            expectedReal = 0.1f * (float) length;
        } else if (k == 3 || k == length - 3) {
            expectedReal = 0.5f * half;
        } else if (k == 5) {
            expectedImaginary = -0.25f * half;
        } else if (k == length - 5) {
            expectedImaginary = 0.25f * half;
        }
        TEST_ASSERT_FLOAT_WITHIN(0.0001f, expectedReal,
            FLOAT_ARRAY(real)[k]);
        TEST_ASSERT_FLOAT_WITHIN(0.0001f, expectedImaginary,
            FLOAT_ARRAY(imaginary)[k]);
    }

    sig_FFT_destroy(&allocator, fft);
}

void test_sig_FFT_forward_shortLengths(void) {
    struct sig_Status status;
    sig_Status_init(&status);

    // The transform of one sample is the sample itself.
    struct sig_FFT* one = sig_FFT_new(&allocator, 1, &status);
    TEST_ASSERT_EQUAL(SIG_RESULT_SUCCESS, status.result);
    float oneReal[1] = {3.0f};
    float oneImaginary[1] = {-2.0f};
    sig_FFT_forward(one, oneReal, oneImaginary);
    TEST_ASSERT_EQUAL_FLOAT(3.0f, oneReal[0]);
    TEST_ASSERT_EQUAL_FLOAT(-2.0f, oneImaginary[0]);
    sig_FFT_destroy(&allocator, one);

    // The transform of two samples is their sum and their difference.
    sig_Status_reset(&status);
    struct sig_FFT* two = sig_FFT_new(&allocator, 2, &status);
    TEST_ASSERT_EQUAL(SIG_RESULT_SUCCESS, status.result);
    float twoReal[2] = {3.0f, 1.0f};
    float twoImaginary[2] = {0.5f, -0.25f};
    sig_FFT_forward(two, twoReal, twoImaginary);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 4.0f, twoReal[0]);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.25f, twoImaginary[0]);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 2.0f, twoReal[1]);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.75f, twoImaginary[1]);
    sig_FFT_destroy(&allocator, two);
}

void test_sig_FFT_inverse(void) {
    size_t length = 64;
    struct sig_FFT* fft = sig_FFT_new(&allocator, length, NULL);
    float_array_ptr real = sig_samples_new(&allocator, length);
    float_array_ptr imaginary = sig_samples_new(&allocator, length);
    sig_fillWithSilence(real, length);
    sig_fillWithSilence(imaginary, length);

    // A single bin becomes a complex exponential at its frequency.
    FLOAT_ARRAY(real)[2] = 1.0f;
    sig_FFT_inverse(fft, real, imaginary);
    for (size_t n = 0; n < length; n++) {
        float t = sig_TWOPI * 2.0f * (float) n / (float) length;
        TEST_ASSERT_FLOAT_WITHIN(0.0001f, cosf(t), FLOAT_ARRAY(real)[n]);
        TEST_ASSERT_FLOAT_WITHIN(0.0001f, sinf(t),
            FLOAT_ARRAY(imaginary)[n]);
    }

    // Transforming forward and then back multiplies the signal by the length.
    for (size_t n = 0; n < length; n++) {
        FLOAT_ARRAY(real)[n] = sinf((float) n * 0.37f) + 0.2f;
        FLOAT_ARRAY(imaginary)[n] = 0.0f;
    }
    sig_FFT_forward(fft, real, imaginary);
    sig_FFT_inverse(fft, real, imaginary);
    for (size_t n = 0; n < length; n++) {
        TEST_ASSERT_FLOAT_WITHIN(0.001f,
            (sinf((float) n * 0.37f) + 0.2f) * (float) length,
            FLOAT_ARRAY(real)[n]);
        TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, FLOAT_ARRAY(imaginary)[n]);
    }

    sig_FFT_destroy(&allocator, fft);
}

// Calculates one bin of an unscaled Fourier transform, slowly but accurately. A
// direction of -1.0 is the forward transform, and 1.0 is the inverse.
void directTransformBin(const float* real, const float* imaginary,
    size_t length, size_t bin, double direction, double* binReal,
    double* binImaginary) {
    const double twoPi = 6.283185307179586;
    double sumReal = 0.0;
    double sumImaginary = 0.0;
    for (size_t n = 0; n < length; n++) {
        // The angle repeats every length samples. Wrapping it keeps it
        // accurate.
        double angle = direction * twoPi *
            (double) ((bin * n) % length) / (double) length;
        double c = cos(angle);
        double s = sin(angle);
        sumReal += (double) real[n] * c - (double) imaginary[n] * s;
        sumImaginary += (double) real[n] * s + (double) imaginary[n] * c;
    }
    *binReal = sumReal;
    *binImaginary = sumImaginary;
}

void test_sig_FFT_matchesDirectTransform(void) {
    size_t lengths[4] = {2, 8, 64, 1024};
    double directions[2] = {-1.0, 1.0};

    for (size_t i = 0; i < 4; i++) {
        size_t length = lengths[i];
        struct sig_FFT* fft = sig_FFT_new(&allocator, length, NULL);
        float_array_ptr input = sig_samples_new(&allocator, length * 2);
        float_array_ptr output = sig_samples_new(&allocator, length * 2);
        float* inputReal = FLOAT_ARRAY(input);
        float* inputImaginary = inputReal + length;
        float* outputReal = FLOAT_ARRAY(output);
        float* outputImaginary = outputReal + length;

        for (size_t d = 0; d < 2; d++) {
            for (size_t n = 0; n < length; n++) {
                inputReal[n] = sinf((float) n * 0.37f) + 0.2f;
                inputImaginary[n] = 0.5f * cosf((float) n * 1.13f) - 0.1f;
                outputReal[n] = inputReal[n];
                outputImaginary[n] = inputImaginary[n];
            }

            if (directions[d] < 0.0) {
                sig_FFT_forward(fft, outputReal, outputImaginary);
            } else {
                sig_FFT_inverse(fft, outputReal, outputImaginary);
            }

            double largest = 0.0;
            double largestError = 0.0;
            for (size_t k = 0; k < length; k++) {
                double expectedReal;
                double expectedImaginary;
                directTransformBin(inputReal, inputImaginary, length, k,
                    directions[d], &expectedReal, &expectedImaginary);
                double magnitude = hypot(expectedReal, expectedImaginary);
                double error = hypot((double) outputReal[k] - expectedReal,
                    (double) outputImaginary[k] - expectedImaginary);
                largest = magnitude > largest ? magnitude : largest;
                largestError = error > largestError ? error : largestError;
            }
            TEST_ASSERT_TRUE(largest > 0.0);
            TEST_ASSERT_TRUE_MESSAGE(largestError <= 1.0e-4 * largest,
                "the transform differs from the direct sum");
        }

        sig_FFT_destroy(&allocator, fft);
    }
}

void test_sig_FFT_rejectsInvalidLengths(void) {
    size_t invalidLengths[4] = {0, 3, 6, 1000};
    float cosines[500];
    float sines[500];

    for (size_t i = 0; i < 4; i++) {
        size_t length = invalidLengths[i];
        struct sig_Status status;
        sig_Status_init(&status);

        TEST_ASSERT_NULL(sig_FFT_new(&allocator, length, &status));
        TEST_ASSERT_EQUAL(SIG_ERROR_INVALID_ARGUMENT, status.result);

        struct sig_FFT fft;
        sig_Status_reset(&status);
        sig_FFT_init(&fft, length, cosines, sines, &status);
        TEST_ASSERT_EQUAL(SIG_ERROR_INVALID_ARGUMENT, status.result);

        // A rejected FFT doesn't change its arrays.
        float real[8];
        float imaginary[8];
        for (size_t n = 0; n < 8; n++) {
            real[n] = (float) n + 1.0f;
            imaginary[n] = -(float) n;
        }
        sig_FFT_forward(&fft, real, imaginary);
        sig_FFT_inverse(&fft, real, imaginary);
        for (size_t n = 0; n < 8; n++) {
            TEST_ASSERT_EQUAL_FLOAT((float) n + 1.0f, real[n]);
            TEST_ASSERT_EQUAL_FLOAT(-(float) n, imaginary[n]);
        }
    }

    // A power of two is accepted.
    struct sig_Status status;
    sig_Status_init(&status);
    struct sig_FFT fft;
    sig_FFT_init(&fft, 8, cosines, sines, &status);
    TEST_ASSERT_EQUAL(SIG_RESULT_SUCCESS, status.result);
}

void test_sig_waveform_harmonicGain(void) {
    // A sine contains only its fundamental.
    TEST_ASSERT_EQUAL_FLOAT(1.0f,
        sig_waveform_harmonicGain(sig_StandardWaveform_SINE, 1));
    TEST_ASSERT_EQUAL_FLOAT(0.0f,
        sig_waveform_harmonicGain(sig_StandardWaveform_SINE, 2));
    TEST_ASSERT_EQUAL_FLOAT(0.0f,
        sig_waveform_harmonicGain(sig_StandardWaveform_SINE, 3));

    // Triangles contain only odd harmonics, falling by 1/k^2.
    TEST_ASSERT_EQUAL_FLOAT(8.0f / (sig_PI * sig_PI),
        sig_waveform_harmonicGain(sig_StandardWaveform_TRIANGLE, 1));
    TEST_ASSERT_EQUAL_FLOAT(0.0f,
        sig_waveform_harmonicGain(sig_StandardWaveform_TRIANGLE, 2));
    TEST_ASSERT_EQUAL_FLOAT(8.0f / (9.0f * sig_PI * sig_PI),
        sig_waveform_harmonicGain(sig_StandardWaveform_TRIANGLE, 3));

    // Rising saws contain every harmonic, falling by 1/k,
    // with negative sine gains.
    TEST_ASSERT_EQUAL_FLOAT(-2.0f / sig_PI,
        sig_waveform_harmonicGain(sig_StandardWaveform_SAW, 1));
    TEST_ASSERT_EQUAL_FLOAT(-1.0f / sig_PI,
        sig_waveform_harmonicGain(sig_StandardWaveform_SAW, 2));
    TEST_ASSERT_EQUAL_FLOAT(-2.0f / (3.0f * sig_PI),
        sig_waveform_harmonicGain(sig_StandardWaveform_SAW, 3));

    // Squares contain only odd harmonics, falling by 1/k.
    TEST_ASSERT_EQUAL_FLOAT(4.0f / sig_PI,
        sig_waveform_harmonicGain(sig_StandardWaveform_SQUARE, 1));
    TEST_ASSERT_EQUAL_FLOAT(0.0f,
        sig_waveform_harmonicGain(sig_StandardWaveform_SQUARE, 2));
    TEST_ASSERT_EQUAL_FLOAT(4.0f / (3.0f * sig_PI),
        sig_waveform_harmonicGain(sig_StandardWaveform_SQUARE, 3));

    // Reverse saws are inverted saws.
    for (size_t k = 1; k <= 3; k++) {
        TEST_ASSERT_EQUAL_FLOAT(
            -sig_waveform_harmonicGain(sig_StandardWaveform_SAW, k),
            sig_waveform_harmonicGain(sig_StandardWaveform_REVERSE_SAW, k));
    }
}

void test_sig_waveform_harmonicTaper(void) {
    // Without a taper, every harmonic keeps its full gain.
    for (size_t k = 1; k <= 3; k++) {
        TEST_ASSERT_EQUAL_FLOAT(1.0f,
            sig_waveform_harmonicTaper(sig_HarmonicTaper_NONE, k, 3));
    }

    // The Lanczos taper reduces higher harmonics more. The fundamental always
    // keeps its full gain.
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f,
        sig_waveform_harmonicTaper(sig_HarmonicTaper_LANCZOS, 1, 3));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.7071068f,
        sig_waveform_harmonicTaper(sig_HarmonicTaper_LANCZOS, 2, 3));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.3333333f,
        sig_waveform_harmonicTaper(sig_HarmonicTaper_LANCZOS, 3, 3));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f,
        sig_waveform_harmonicTaper(sig_HarmonicTaper_LANCZOS, 1, 1));
}

void test_sig_STANDARD_WAVEFORMS(void) {
    // Each standard waveform pairs its naive generator
    // with the generator for its harmonic series.
    sig_waveform_generator generators[sig_StandardWaveform_COUNT] = {
        sig_waveform_sine,
        sig_waveform_triangle,
        sig_waveform_saw,
        sig_waveform_square,
        sig_waveform_reverseSaw
    };
    sig_waveform_harmonicGenerator harmonics[sig_StandardWaveform_COUNT] = {
        sig_waveform_sineHarmonicGain,
        sig_waveform_triangleHarmonicGain,
        sig_waveform_sawHarmonicGain,
        sig_waveform_squareHarmonicGain,
        sig_waveform_reverseSawHarmonicGain
    };

    for (size_t i = 0; i < sig_StandardWaveform_COUNT; i++) {
        TEST_ASSERT_TRUE(sig_STANDARD_WAVEFORMS[i].generate == generators[i]);
        TEST_ASSERT_TRUE(sig_STANDARD_WAVEFORMS[i].harmonic == harmonics[i]);
    }

    // Triangle harmonics are cosines; the others are sines.
    for (size_t i = 0; i < sig_StandardWaveform_COUNT; i++) {
        float expectedPhase = i == sig_StandardWaveform_TRIANGLE ?
            0.25f : 0.0f;
        TEST_ASSERT_EQUAL_FLOAT(expectedPhase,
            sig_STANDARD_WAVEFORMS[i].harmonicPhase);
    }
}

void test_sig_waveform_sinePhaseTriangle(void) {
    // Like a sine, the triangle starts at zero and peaks a quarter of the way
    // through the cycle.
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
        sig_waveform_sinePhaseTriangle(0.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.5f,
        sig_waveform_sinePhaseTriangle(sig_PI / 4.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f,
        sig_waveform_sinePhaseTriangle(sig_PI / 2.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
        sig_waveform_sinePhaseTriangle(sig_PI));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, -1.0f,
        sig_waveform_sinePhaseTriangle(sig_PI * 1.5f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, -0.5f,
        sig_waveform_sinePhaseTriangle(sig_PI * 1.75f));
}

void test_sig_waveform_sinePhaseSaw(void) {
    // Like a sine, the saw starts at zero and rises. It peaks halfway through
    // the cycle, then drops to its lowest value and rises back to zero.
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, sig_waveform_sinePhaseSaw(0.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.5f,
        sig_waveform_sinePhaseSaw(sig_PI / 2.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f,
        sig_waveform_sinePhaseSaw(sig_PI - 0.001f));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, -1.0f,
        sig_waveform_sinePhaseSaw(sig_PI + 0.001f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, -0.5f,
        sig_waveform_sinePhaseSaw(sig_PI * 1.5f));
}

void test_sig_waveform_sinePhaseHarmonicGain(void) {
    // The triangle has only odd harmonics. They fall by 1/k^2 and alternate in
    // sign.
    TEST_ASSERT_EQUAL_FLOAT(8.0f / (sig_PI * sig_PI),
        sig_waveform_sinePhaseTriangleHarmonicGain(1));
    TEST_ASSERT_EQUAL_FLOAT(0.0f,
        sig_waveform_sinePhaseTriangleHarmonicGain(2));
    TEST_ASSERT_EQUAL_FLOAT(-8.0f / (9.0f * sig_PI * sig_PI),
        sig_waveform_sinePhaseTriangleHarmonicGain(3));
    TEST_ASSERT_EQUAL_FLOAT(8.0f / (25.0f * sig_PI * sig_PI),
        sig_waveform_sinePhaseTriangleHarmonicGain(5));

    // The saw has every harmonic. They fall by 1/k and alternate in sign.
    TEST_ASSERT_EQUAL_FLOAT(2.0f / sig_PI,
        sig_waveform_sinePhaseSawHarmonicGain(1));
    TEST_ASSERT_EQUAL_FLOAT(-1.0f / sig_PI,
        sig_waveform_sinePhaseSawHarmonicGain(2));
    TEST_ASSERT_EQUAL_FLOAT(2.0f / (3.0f * sig_PI),
        sig_waveform_sinePhaseSawHarmonicGain(3));
}

void test_sig_SINE_PHASE_WAVEFORMS(void) {
    size_t numSamples = 4096;

    // The fundamental of each waveforms should be in phase with a sine.
    // It does not have a cosine component, and the sine component is positive.
    for (size_t i = 0; i < sig_StandardWaveform_COUNT; i++) {
        const struct sig_WaveformShape* shape = &sig_SINE_PHASE_WAVEFORMS[i];
        double sineComponent = 0.0;
        double cosineComponent = 0.0;
        for (size_t n = 0; n < numSamples; n++) {
            float phase = sig_TWOPI * (float) n / (float) numSamples;
            float sample = shape->generate(phase);
            sineComponent += sample * sinf(phase);
            cosineComponent += sample * cosf(phase);
        }

        TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f,
            (float) (2.0 * cosineComponent / (double) numSamples));
        TEST_ASSERT_TRUE(sineComponent > 0.0);
        TEST_ASSERT_TRUE(shape->harmonic(1) > 0.0f);
        TEST_ASSERT_EQUAL_FLOAT(0.0f, shape->harmonicPhase);
    }
}

struct sig_Buffer* newSineTable(size_t length) {
    struct sig_Buffer* sineTable = sig_Buffer_new(&allocator, length);
    sig_Buffer_fillWithWaveform(sineTable, sig_waveform_sine,
        (float) length, 0.0f, 1.0f);

    return sineTable;
}

bool isNearDiscontinuity(float phase) {
    float distance = 0.05f;
    return phase < distance || phase > 1.0f - distance ||
        fabsf(phase - 0.5f) < distance;
}

// Fills a table with each shape's harmonics, checking that it matches the
// shape's naive waveform.
void testAssertHarmonicsMatchWaveforms(const struct sig_WaveformShape* shapes,
    size_t numShapes) {
    size_t length = 4096;
    struct sig_FFT* fft = sig_FFT_new(&allocator, length, NULL);
    float_array_ptr imaginary = sig_samples_new(&allocator, length);
    struct sig_Buffer* table = sig_Buffer_new(&allocator, length);

    for (size_t waveform = 0; waveform < numShapes; waveform++) {
        sig_Buffer_fillWithHarmonics(table, fft, imaginary, &shapes[waveform],
            500, sig_HarmonicTaper_NONE);

        // Away from discontinuities, where band-limited waveforms ring,
        // the table should match the naive waveform.
        for (size_t i = 0; i < length; i++) {
            float phase = (float) i / (float) length;
            if (isNearDiscontinuity(phase)) {
                continue;
            }

            float expected = shapes[waveform].generate(phase * sig_TWOPI);
            TEST_ASSERT_FLOAT_WITHIN(0.01f, expected,
                FLOAT_ARRAY(table->samples)[i]);
        }
    }

    sig_Buffer_destroy(&allocator, table);
    allocator.impl->free(&allocator, imaginary);
    sig_FFT_destroy(&allocator, fft);
}

void test_sig_Buffer_fillWithHarmonics_matchesWaveforms(void) {
    testAssertHarmonicsMatchWaveforms(sig_STANDARD_WAVEFORMS,
        sig_StandardWaveform_COUNT);
}

void test_sig_Buffer_fillWithHarmonics_matchesSinePhaseWaveforms(void) {
    testAssertHarmonicsMatchWaveforms(sig_SINE_PHASE_WAVEFORMS,
        sig_StandardWaveform_COUNT);
}

void test_sig_Buffer_fillWithHarmonics_limitsHarmonics(void) {
    size_t length = 64;
    struct sig_FFT* fft = sig_FFT_new(&allocator, length, NULL);
    float_array_ptr imaginary = sig_samples_new(&allocator, length);
    struct sig_Buffer* limited = sig_Buffer_new(&allocator, length);
    struct sig_Buffer* expected = sig_Buffer_new(&allocator, length);
    const struct sig_WaveformShape* saw =
        &sig_STANDARD_WAVEFORMS[sig_StandardWaveform_SAW];

    // A 64-sample table can contain up to 31 harmonics without aliasing.
    sig_Buffer_fillWithHarmonics(expected, fft, imaginary, saw, 31,
        sig_HarmonicTaper_LANCZOS);
    sig_Buffer_fillWithHarmonics(limited, fft, imaginary, saw, 1000,
        sig_HarmonicTaper_LANCZOS);

    TEST_ASSERT_EQUAL_FLOAT_ARRAY(FLOAT_ARRAY(expected->samples),
        FLOAT_ARRAY(limited->samples), length);

    sig_Buffer_destroy(&allocator, limited);
    sig_Buffer_destroy(&allocator, expected);
    allocator.impl->free(&allocator, imaginary);
    sig_FFT_destroy(&allocator, fft);
}

float maxSample(float* samples, size_t length) {
    float max = samples[0];
    for (size_t i = 1; i < length; i++) {
        if (samples[i] > max) {
            max = samples[i];
        }
    }

    return max;
}

void test_sig_Buffer_fillWithHarmonics_lanczosLimitsOvershoot(void) {
    size_t length = 4096;
    struct sig_FFT* fft = sig_FFT_new(&allocator, length, NULL);
    float_array_ptr imaginary = sig_samples_new(&allocator, length);
    struct sig_Buffer* table = sig_Buffer_new(&allocator, length);

    // Without a taper, a square overshoots each jump of 2.0
    // by about 9%, peaking near 1.18.
    sig_Buffer_fillWithHarmonics(table, fft, imaginary,
        &sig_STANDARD_WAVEFORMS[sig_StandardWaveform_SQUARE], 64,
        sig_HarmonicTaper_NONE);
    TEST_ASSERT_TRUE(maxSample(table->samples, length) > 1.15f);

    // Lanczos sigma factors reduce the overshoot to about 1.2%.
    sig_Buffer_fillWithHarmonics(table, fft, imaginary,
        &sig_STANDARD_WAVEFORMS[sig_StandardWaveform_SQUARE], 64,
        sig_HarmonicTaper_LANCZOS);
    TEST_ASSERT_TRUE(maxSample(table->samples, length) < 1.03f);

    sig_Buffer_destroy(&allocator, table);
    allocator.impl->free(&allocator, imaginary);
    sig_FFT_destroy(&allocator, fft);
}

// Measures the amplitude of one harmonic of a single-cycle table
// using a single bin of a discrete Fourier transform.
// Sums are accumulated in double precision so that the measurement
// can resolve components far quieter than the signal.
double harmonicAmplitude(float* samples, size_t length, size_t harmonic) {
    double re = 0.0;
    double im = 0.0;
    for (size_t i = 0; i < length; i++) {
        double angle = 6.283185307179586 *
            (double) ((harmonic * i) % length) / (double) length;
        re += samples[i] * cos(angle);
        im += samples[i] * sin(angle);
    }

    return 2.0 * sqrt(re * re + im * im) / (double) length;
}

void test_sig_Buffer_fillWithHarmonics_isBandlimited(void) {
    size_t length = 4096;
    size_t numHarmonics = 20;
    struct sig_FFT* fft = sig_FFT_new(&allocator, length, NULL);
    float_array_ptr imaginary = sig_samples_new(&allocator, length);
    struct sig_Buffer* table = sig_Buffer_new(&allocator, length);
    enum sig_HarmonicTaper tapers[2] = {
        sig_HarmonicTaper_NONE,
        sig_HarmonicTaper_LANCZOS
    };

    for (size_t i = 0; i < 2; i++) {
        sig_Buffer_fillWithHarmonics(table, fft, imaginary,
            &sig_STANDARD_WAVEFORMS[sig_StandardWaveform_SAW], numHarmonics,
            tapers[i]);

        // The highest harmonic is present, weighted by the taper.
        float expected = 2.0f / (sig_PI * numHarmonics) *
            sig_waveform_harmonicTaper(tapers[i], numHarmonics,
                numHarmonics);
        TEST_ASSERT_FLOAT_WITHIN(0.0001f, expected,
            harmonicAmplitude(table->samples, length, numHarmonics));

        for (size_t harmonic = numHarmonics + 1; harmonic < length / 2;
            harmonic++) {
            TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
                harmonicAmplitude(table->samples, length, harmonic));
        }
    }

    sig_Buffer_destroy(&allocator, table);
    allocator.impl->free(&allocator, imaginary);
    sig_FFT_destroy(&allocator, fft);
}

// Creates a bank whose tables each contain a single value,
// ten times their index, so the table being read is easy to identify.
struct sig_WavetableBank* newConstantWavetableBank(size_t numTables) {
    struct sig_WavetableBank* bank = sig_WavetableBank_new(&allocator,
        numTables, 16);
    for (size_t i = 0; i < numTables; i++) {
        sig_Buffer_fillWithValue(bank->waves[i], (float) i * 10.0f);
    }

    return bank;
}

void test_sig_WavetableBank_readLinearAtPhase_wrapsTableIndex(void) {
    struct sig_WavetableBank* bank = newConstantWavetableBank(4);
    float phase = 0.3f;

    // Indices within the bank crossfade between neighbouring tables.
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 15.0f,
        sig_WavetableBank_readLinearAtPhase(bank, 1.5f, phase));

    // The last table crossfades back into the first.
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 15.0f,
        sig_WavetableBank_readLinearAtPhase(bank, 3.5f, phase));

    // Indices beyond the end wrap around to the start.
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
        sig_WavetableBank_readLinearAtPhase(bank, 4.0f, phase));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 12.5f,
        sig_WavetableBank_readLinearAtPhase(bank, 5.25f, phase));

    // Negative indices wrap around to the end.
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 30.0f,
        sig_WavetableBank_readLinearAtPhase(bank, -1.0f, phase));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 15.0f,
        sig_WavetableBank_readLinearAtPhase(bank, -0.5f, phase));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 22.5f,
        sig_WavetableBank_readLinearAtPhase(bank, -4.75f, phase));

    // Tiny negative indices, which round to the length of the bank
    // when wrapped, read the first table.
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
        sig_WavetableBank_readLinearAtPhase(bank, -1.0e-9f, phase));

    sig_WavetableBank_destroy(&allocator, bank);
}

void test_sig_WavetableBank_init(void) {
    // The caller allocates the tables.
    float ones[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    float threes[4] = {3.0f, 3.0f, 3.0f, 3.0f};
    struct sig_Buffer first = {.length = 4, .samples = ones};
    struct sig_Buffer second = {.length = 4, .samples = threes};
    struct sig_Buffer* waves[2] = {&first, &second};
    struct sig_WavetableBank bank;
    sig_WavetableBank_init(&bank, waves, 2);

    TEST_ASSERT_EQUAL_FLOAT(1.0f,
        sig_WavetableBank_readLinearAtPhase(&bank, 0.0f, 0.25f));
    TEST_ASSERT_EQUAL_FLOAT(2.0f,
        sig_WavetableBank_readLinearAtPhase(&bank, 0.5f, 0.25f));
    TEST_ASSERT_EQUAL_FLOAT(3.0f,
        sig_WavetableBank_readLinearAtPhase(&bank, 1.0f, 0.25f));
}

void test_sig_osc_WavetableBank_tableIndexIsCyclic(void) {
    struct sig_WavetableBank* bank = newConstantWavetableBank(4);
    struct sig_osc_WavetableBank osc;
    sig_osc_WavetableBank_init(&osc, bank);
    float eoc = 0.0f;

    // Each table occupies an equal share of one cycle of the index,
    // and the last table crossfades back into the first.
    float tableIndices[9] = {
        0.0f, 0.25f, 0.5f, 0.75f, 0.875f, 1.0f, 1.25f, -0.25f, -0.125f
    };
    float expected[9] = {
        0.0f, 10.0f, 20.0f, 30.0f, 15.0f, 0.0f, 10.0f, 30.0f, 15.0f
    };

    for (size_t i = 0; i < 9; i++) {
        TEST_ASSERT_FLOAT_WITHIN(0.0001f, expected[i],
            sig_osc_WavetableBank_generate(&osc, 440.0f, 0.0f,
                tableIndices[i], 44100.0f, &eoc));
    }

    sig_WavetableBank_destroy(&allocator, bank);
}

void test_sig_osc_WavetableBank_tableIndex(void) {
    struct sig_WavetableBank* bank = newConstantWavetableBank(4);
    struct sig_osc_WavetableBank osc;
    sig_osc_WavetableBank_init(&osc, bank);
    float eoc = 0.0f;

    // Each table's index reads exactly that table,
    // including the last, which does not wrap back to the first.
    for (size_t table = 0; table < 4; table++) {
        float tableIndex = sig_osc_WavetableBank_tableIndex(table, 4);
        TEST_ASSERT_FLOAT_WITHIN(0.0001f, (float) table * 10.0f,
            sig_osc_WavetableBank_generate(&osc, 440.0f, 0.0f, tableIndex,
                44100.0f, &eoc));
    }

    sig_WavetableBank_destroy(&allocator, bank);
}

size_t highestHarmonic(float* samples, size_t length) {
    size_t highest = 0;
    for (size_t harmonic = 1; harmonic < length / 2; harmonic++) {
        if (harmonicAmplitude(samples, length, harmonic) > 0.0001f) {
            highest = harmonic;
        }
    }

    return highest;
}

struct sig_AdditiveWavetableBank* newStandardWavetableBank(size_t numLevels,
    size_t tableLength, float lowestFrequency, float maxHarmonicFrequency,
    enum sig_HarmonicTaper taper) {
    return sig_AdditiveWavetableBank_new(&allocator, sig_STANDARD_WAVEFORMS,
        sig_StandardWaveform_COUNT, numLevels, tableLength, lowestFrequency,
        maxHarmonicFrequency, taper, NULL);
}

void test_sig_AdditiveWavetableBank_harmonicsStayBelowMax(void) {
    size_t numLevels = 6;
    size_t tableLength = 2048;
    float lowestFrequency = 20.0f;
    float maxHarmonicFrequency = 2000.0f;
    struct sig_AdditiveWavetableBank* bank =
        newStandardWavetableBank(numLevels, tableLength,
            lowestFrequency, maxHarmonicFrequency, sig_HarmonicTaper_NONE);

    for (size_t level = 0; level < numLevels; level++) {
        float topOfOctave = lowestFrequency * powf(2.0f, (float) level + 1);
        size_t expectedHarmonics = (size_t) (maxHarmonicFrequency /
            topOfOctave);
        if (expectedHarmonics < 1) {
            expectedHarmonics = 1;
        }

        // Each level contains as many harmonics as fit below the maximum
        // at the top of its octave, and always at least the fundamental.
        struct sig_Buffer* saw =
            bank->levels[level]->waves[sig_StandardWaveform_SAW];
        TEST_ASSERT_EQUAL_size_t(expectedHarmonics,
            highestHarmonic(saw->samples, tableLength));

        struct sig_Buffer* sine =
            bank->levels[level]->waves[sig_StandardWaveform_SINE];
        TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f,
            harmonicAmplitude(sine->samples, tableLength, 1));
        TEST_ASSERT_EQUAL_size_t(1,
            highestHarmonic(sine->samples, tableLength));
    }

    sig_AdditiveWavetableBank_destroy(&allocator, bank);
}

void test_sig_AdditiveWavetableBank_rejectsInvalidTableLength(void) {
    struct sig_Status status;
    sig_Status_init(&status);

    struct sig_AdditiveWavetableBank* bank = sig_AdditiveWavetableBank_new(
        &allocator, sig_STANDARD_WAVEFORMS, sig_StandardWaveform_COUNT, 4,
        1000, 20.0f, 2000.0f, sig_HarmonicTaper_NONE, &status);

    TEST_ASSERT_NULL(bank);
    TEST_ASSERT_EQUAL(SIG_ERROR_INVALID_ARGUMENT, status.result);

    // A power of two is accepted.
    sig_Status_reset(&status);
    bank = sig_AdditiveWavetableBank_new(&allocator, sig_STANDARD_WAVEFORMS,
        sig_StandardWaveform_COUNT, 4, 1024, 20.0f, 2000.0f,
        sig_HarmonicTaper_NONE, &status);

    TEST_ASSERT_NOT_NULL(bank);
    TEST_ASSERT_EQUAL(SIG_RESULT_SUCCESS, status.result);

    sig_AdditiveWavetableBank_destroy(&allocator, bank);
}

// A custom shape that contains only its second harmonic.
float secondHarmonicGenerate(float phase) {
    return sinf(2.0f * phase);
}

float secondHarmonicGain(size_t harmonic) {
    return harmonic == 2 ? 1.0f : 0.0f;
}

void test_sig_AdditiveWavetableBank_init(void) {
    // The tables should be the same as the ones generated by
    // sig_AdditiveWavetableBank_new().
    enum { NUM_LEVELS = 2, NUM_SHAPES = sig_StandardWaveform_COUNT,
        TABLE_LENGTH = 64 };
    static float samples[NUM_LEVELS][NUM_SHAPES][TABLE_LENGTH];
    struct sig_Buffer buffers[NUM_LEVELS][NUM_SHAPES];
    struct sig_Buffer* waves[NUM_LEVELS][NUM_SHAPES];
    struct sig_WavetableBank banks[NUM_LEVELS];
    struct sig_WavetableBank* levels[NUM_LEVELS];
    for (size_t level = 0; level < NUM_LEVELS; level++) {
        for (size_t shape = 0; shape < NUM_SHAPES; shape++) {
            buffers[level][shape].length = TABLE_LENGTH;
            buffers[level][shape].samples = samples[level][shape];
            waves[level][shape] = &buffers[level][shape];
        }
        sig_WavetableBank_init(&banks[level], waves[level], NUM_SHAPES);
        levels[level] = &banks[level];
    }

    struct sig_Status status;
    sig_Status_init(&status);
    float cosines[TABLE_LENGTH / 2];
    float sines[TABLE_LENGTH / 2];
    float imaginary[TABLE_LENGTH];
    struct sig_FFT fft;
    sig_FFT_init(&fft, TABLE_LENGTH, cosines, sines, &status);

    struct sig_AdditiveWavetableBank bank;
    sig_AdditiveWavetableBank_init(&bank, sig_STANDARD_WAVEFORMS, NUM_SHAPES,
        levels, NUM_LEVELS, TABLE_LENGTH, 100.0f, 2000.0f,
        sig_HarmonicTaper_LANCZOS, &fft, imaginary, &status);
    TEST_ASSERT_EQUAL(SIG_RESULT_SUCCESS, status.result);

    struct sig_AdditiveWavetableBank* expected = newStandardWavetableBank(
        NUM_LEVELS, TABLE_LENGTH, 100.0f, 2000.0f, sig_HarmonicTaper_LANCZOS);
    for (size_t level = 0; level < NUM_LEVELS; level++) {
        for (size_t shape = 0; shape < NUM_SHAPES; shape++) {
            TEST_ASSERT_EQUAL_FLOAT_ARRAY(
                FLOAT_ARRAY(expected->levels[level]->waves[shape]->samples),
                samples[level][shape], TABLE_LENGTH);
        }
    }
    sig_AdditiveWavetableBank_destroy(&allocator, expected);

    // The table length must be a power of two.
    sig_Status_reset(&status);
    sig_AdditiveWavetableBank_init(&bank, sig_STANDARD_WAVEFORMS, NUM_SHAPES,
        levels, NUM_LEVELS, 63, 100.0f, 2000.0f, sig_HarmonicTaper_LANCZOS,
        &fft, imaginary, &status);
    TEST_ASSERT_EQUAL(SIG_ERROR_INVALID_ARGUMENT, status.result);
}

void test_sig_AdditiveWavetableBank_customShapes(void) {
    size_t numLevels = 4;
    size_t tableLength = 2048;
    struct sig_WaveformShape shapes[2] = {
        sig_STANDARD_WAVEFORMS[sig_StandardWaveform_SINE],
        {
            .generate = secondHarmonicGenerate,
            .harmonic = secondHarmonicGain,
            .harmonicPhase = 0.0f
        }
    };
    struct sig_AdditiveWavetableBank* bank = sig_AdditiveWavetableBank_new(
        &allocator, shapes, 2, numLevels, tableLength, 20.0f, 2000.0f,
        sig_HarmonicTaper_NONE, NULL);

    // Each level contains one table for each shape.
    for (size_t level = 0; level < numLevels; level++) {
        TEST_ASSERT_EQUAL_size_t(2, bank->levels[level]->length);
    }

    // The custom shape's table contains only its second harmonic.
    struct sig_Buffer* custom = bank->levels[0]->waves[1];
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f,
        harmonicAmplitude(custom->samples, tableLength, 2));
    TEST_ASSERT_EQUAL_size_t(2, highestHarmonic(custom->samples, tableLength));

    // The oscillator divides each cycle of its table index between the
    // bank's shapes, so an index of 0.5 reads the custom shape.
    for (size_t i = 0; i < 16; i++) {
        float phase = (float) i / 16.0f;
        struct sig_osc_AdditiveWavetableBank osc;
        sig_osc_AdditiveWavetableBank_init(&osc, bank);
        float eoc = 0.0f;
        float sample = sig_osc_AdditiveWavetableBank_generate(&osc, 100.0f,
            phase, 0.5f, 44100.0f, &eoc);
        TEST_ASSERT_FLOAT_WITHIN(0.001f, secondHarmonicGenerate(
            phase * sig_TWOPI), sample);
    }

    sig_AdditiveWavetableBank_destroy(&allocator, bank);
}

void test_sig_AdditiveWavetableBank_tapersEachLevel(void) {
    size_t numLevels = 6;
    size_t tableLength = 2048;
    struct sig_AdditiveWavetableBank* untapered =
        newStandardWavetableBank(numLevels, tableLength,
            20.0f, 2000.0f, sig_HarmonicTaper_NONE);
    struct sig_AdditiveWavetableBank* tapered =
        newStandardWavetableBank(numLevels, tableLength,
            20.0f, 2000.0f, sig_HarmonicTaper_LANCZOS);

    // The lowest level's untapered square shows the full overshoot.
    TEST_ASSERT_TRUE(maxSample(
        untapered->levels[0]->waves[sig_StandardWaveform_SQUARE]->samples,
        tableLength) > 1.15f);

    // Tapering reduces the overshoot. Levels with only a few harmonics are
    // mostly the fundamental, which peaks at 4/pi.
    for (size_t level = 0; level < numLevels; level++) {
        float peak = maxSample(
            tapered->levels[level]->waves[sig_StandardWaveform_SQUARE]->samples,
            tableLength);
        if (sig_AdditiveWavetableBank_numHarmonics(tapered, level) >= 20) {
            TEST_ASSERT_TRUE(peak < 1.03f);
        }
        TEST_ASSERT_TRUE(peak <= 4.0f / sig_PI + 0.001f);
    }

    sig_AdditiveWavetableBank_destroy(&allocator, tapered);
    sig_AdditiveWavetableBank_destroy(&allocator, untapered);
}

void test_sig_AdditiveWavetableBank_levelForFrequency(void) {
    struct sig_AdditiveWavetableBank* bank =
        newStandardWavetableBank(6, 256, 20.0f, 2000.0f,
            sig_HarmonicTaper_NONE);

    // Each octave above the lowest frequency is one level higher.
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
        sig_AdditiveWavetableBank_levelForFrequency(bank, 20.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f,
        sig_AdditiveWavetableBank_levelForFrequency(bank, 40.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 3.0f,
        sig_AdditiveWavetableBank_levelForFrequency(bank, 160.0f));

    // Frequencies within an octave fall between levels.
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 2.5f,
        sig_AdditiveWavetableBank_levelForFrequency(bank,
            20.0f * powf(2.0f, 2.5f)));

    // Negative frequencies use the level of their magnitude.
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f,
        sig_AdditiveWavetableBank_levelForFrequency(bank, -40.0f));

    // Frequencies outside the bank use the nearest level.
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
        sig_AdditiveWavetableBank_levelForFrequency(bank, 5.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
        sig_AdditiveWavetableBank_levelForFrequency(bank, 0.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 5.0f,
        sig_AdditiveWavetableBank_levelForFrequency(bank, 20000.0f));

    sig_AdditiveWavetableBank_destroy(&allocator, bank);
}

void test_sig_AdditiveWavetableBank_readLinearAtPhase(void) {
    struct sig_AdditiveWavetableBank* bank =
        newStandardWavetableBank(6, 2048, 20.0f, 2000.0f,
            sig_HarmonicTaper_NONE);
    float sawIdx = (float) sig_StandardWaveform_SAW;

    for (size_t i = 0; i < 64; i++) {
        float phase = (float) i / 64.0f;
        float levelTwo = sig_WavetableBank_readLinearAtPhase(
            bank->levels[2], sawIdx, phase);
        float levelThree = sig_WavetableBank_readLinearAtPhase(
            bank->levels[3], sawIdx, phase);
        float levelFive = sig_WavetableBank_readLinearAtPhase(
            bank->levels[5], sawIdx, phase);

        // Whole levels read from a single octave's tables.
        TEST_ASSERT_FLOAT_WITHIN(0.00001f, levelTwo,
            sig_AdditiveWavetableBank_readLinearAtPhase(bank, 2.0f,
                sawIdx, phase));

        // Fractional levels crossfade between neighbouring octaves.
        TEST_ASSERT_FLOAT_WITHIN(0.00001f,
            levelTwo * 0.75f + levelThree * 0.25f,
            sig_AdditiveWavetableBank_readLinearAtPhase(bank, 2.25f,
                sawIdx, phase));

        // The highest level has no neighbour above it.
        TEST_ASSERT_FLOAT_WITHIN(0.00001f, levelFive,
            sig_AdditiveWavetableBank_readLinearAtPhase(bank, 5.0f,
                sawIdx, phase));
    }

    sig_AdditiveWavetableBank_destroy(&allocator, bank);
}

void test_sig_osc_AdditiveWavetableBank_sine(void) {
    float sampleRate = 44100.0f;
    float frequency = 440.0f;
    struct sig_AdditiveWavetableBank* bank =
        newStandardWavetableBank(10, 4096, 20.0f,
            20000.0f, sig_HarmonicTaper_NONE);
    struct sig_osc_AdditiveWavetableBank osc;
    sig_osc_AdditiveWavetableBank_init(&osc, bank);

    float eoc = 0.0f;
    for (size_t i = 0; i < 256; i++) {
        float expected = sinf(sig_TWOPI * frequency * (float) i / sampleRate);
        float actual = sig_osc_AdditiveWavetableBank_generate(&osc,
            frequency, 0.0f, 0.0f, sampleRate, &eoc);
        TEST_ASSERT_FLOAT_WITHIN(0.001f, expected, actual);
    }

    sig_AdditiveWavetableBank_destroy(&allocator, bank);
}

// Measures the power of a periodic signal that is not at its harmonics,
// relative to the power at its harmonics, in dB.
// The signal must contain exactly numCycles cycles of its fundamental.
float aliasedPowerRatio(float* samples, size_t length, size_t numCycles) {
    double totalPower = 0.0;
    for (size_t i = 0; i < length; i++) {
        totalPower += (double) samples[i] * (double) samples[i];
    }
    totalPower /= (double) length;

    double harmonicPower = 0.0;
    for (size_t harmonic = 1; harmonic * numCycles < length / 2;
        harmonic++) {
        double amplitude = harmonicAmplitude(samples, length,
            harmonic * numCycles);
        harmonicPower += amplitude * amplitude / 2.0;
    }

    return (float) (10.0 * log10((totalPower - harmonicPower) /
        harmonicPower));
}

void test_sig_osc_AdditiveWavetableBank_aliasesLess(void) {
    float sampleRate = 44100.0f;
    size_t length = 4410;
    size_t numCycles = 123;
    float frequency = (float) numCycles * sampleRate / (float) length;
    float* bandlimited = (float*) allocator.impl->malloc(&allocator,
        sizeof(float) * length);
    float* naive = (float*) allocator.impl->malloc(&allocator,
        sizeof(float) * length);
    float sawIdx = sig_osc_WavetableBank_tableIndex(sig_StandardWaveform_SAW,
        sig_StandardWaveform_COUNT);
    float eoc = 0.0f;

    struct sig_AdditiveWavetableBank* bank =
        newStandardWavetableBank(10, 2048, 20.0f,
            20000.0f, sig_HarmonicTaper_NONE);
    struct sig_osc_AdditiveWavetableBank bandlimitedOsc;
    sig_osc_AdditiveWavetableBank_init(&bandlimitedOsc, bank);

    struct sig_WavetableBank* naiveBank = sig_WavetableBank_new(&allocator,
        sig_StandardWaveform_COUNT, 2048);
    for (size_t waveform = 0; waveform < sig_StandardWaveform_COUNT; waveform++) {
        sig_Buffer_fillWithWaveform(naiveBank->waves[waveform],
            sig_STANDARD_WAVEFORMS[waveform].generate, 2048.0f, 0.0f, 1.0f);
    }
    struct sig_osc_WavetableBank naiveOsc;
    sig_osc_WavetableBank_init(&naiveOsc, naiveBank);

    for (size_t i = 0; i < length; i++) {
        bandlimited[i] = sig_osc_AdditiveWavetableBank_generate(
            &bandlimitedOsc, frequency, 0.0f, sawIdx, sampleRate, &eoc);
        naive[i] = sig_osc_WavetableBank_generate(&naiveOsc, frequency,
            0.0f, sawIdx, sampleRate, &eoc);
    }

    float bandlimitedAliasing = aliasedPowerRatio(bandlimited, length,
        numCycles);
    float naiveAliasing = aliasedPowerRatio(naive, length, numCycles);
    char message[96];
    snprintf(message, sizeof(message),
        "Band-limited aliasing was %.1f dB; naive aliasing was %.1f dB.",
        bandlimitedAliasing, naiveAliasing);
    TEST_ASSERT_TRUE_MESSAGE(bandlimitedAliasing < -60.0f, message);
    TEST_ASSERT_TRUE_MESSAGE(bandlimitedAliasing < naiveAliasing - 30.0f,
        message);

    sig_WavetableBank_destroy(&allocator, naiveBank);
    sig_AdditiveWavetableBank_destroy(&allocator, bank);
    allocator.impl->free(&allocator, naive);
    allocator.impl->free(&allocator, bandlimited);
}

// Generates the first sample of a new band-limited oscillator,
// read at the specified phase.
float firstBandlimitedSample(struct sig_AdditiveWavetableBank* bank,
    float tableIndex, float phase) {
    struct sig_osc_AdditiveWavetableBank osc;
    sig_osc_AdditiveWavetableBank_init(&osc, bank);
    float eoc = 0.0f;

    return sig_osc_AdditiveWavetableBank_generate(&osc, 100.0f, phase,
        tableIndex, 44100.0f, &eoc);
}

void test_sig_osc_AdditiveWavetableBank_tableIndexIsCyclic(void) {
    struct sig_AdditiveWavetableBank* bank =
        newStandardWavetableBank(6, 2048, 20.0f, 2000.0f,
            sig_HarmonicTaper_NONE);
    float tableIndices[3] = {0.0f, 0.3f, 0.9f};

    for (size_t i = 0; i < 64; i++) {
        float phase = (float) i / 64.0f;

        // Shifting the index by whole cycles reads the same waveform.
        for (size_t j = 0; j < 3; j++) {
            float sample = firstBandlimitedSample(bank, tableIndices[j],
                phase);
            TEST_ASSERT_FLOAT_WITHIN(0.0001f, sample,
                firstBandlimitedSample(bank, tableIndices[j] + 1.0f, phase));
            TEST_ASSERT_FLOAT_WITHIN(0.0001f, sample,
                firstBandlimitedSample(bank, tableIndices[j] - 1.0f, phase));
        }

        // The last waveform crossfades back into the first.
        float reverseSaw = firstBandlimitedSample(bank,
            sig_osc_WavetableBank_tableIndex(sig_StandardWaveform_REVERSE_SAW,
                sig_StandardWaveform_COUNT), phase);
        float sine = firstBandlimitedSample(bank, 0.0f, phase);
        TEST_ASSERT_FLOAT_WITHIN(0.0001f, (reverseSaw + sine) / 2.0f,
            firstBandlimitedSample(bank, 0.9f, phase));
    }

    sig_AdditiveWavetableBank_destroy(&allocator, bank);
}

void test_sig_dsp_AdditiveWavetableBankOscillator(void) {
    float sampleRate = audioSettings->sampleRate;
    size_t blockSize = audioSettings->blockSize;
    float frequency = 440.0f;
    struct sig_AdditiveWavetableBank* bank =
        newStandardWavetableBank(10, 4096, 20.0f,
            20000.0f, sig_HarmonicTaper_NONE);

    struct sig_dsp_AdditiveWavetableBankOscillator* osc =
        sig_dsp_AdditiveWavetableBankOscillator_new(&allocator, context);
    osc->wavetables = bank;
    osc->inputs.freq = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, frequency);
    osc->inputs.mul = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 0.5f);
    osc->inputs.add = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 0.25f);

    // The output is a scaled and offset sine,
    // whose phase continues across blocks.
    for (size_t block = 0; block < 2; block++) {
        osc->signal.generate(osc);
        for (size_t i = 0; i < blockSize; i++) {
            float t = (float) (block * blockSize + i) / sampleRate;
            float expected = 0.5f * sinf(sig_TWOPI * frequency * t) + 0.25f;
            TEST_ASSERT_FLOAT_WITHIN(0.001f, expected,
                FLOAT_ARRAY(osc->outputs.main)[i]);
        }
    }

    sig_dsp_AdditiveWavetableBankOscillator_destroy(&allocator, osc);
    sig_AdditiveWavetableBank_destroy(&allocator, bank);
}

void test_sig_Buffer(void) {
    size_t len = 1024;
    struct sig_Buffer* b = sig_Buffer_new(&allocator, len);
    TEST_ASSERT_EQUAL_size_t_MESSAGE(len, b->length,
        "The buffer should be initialized with the correct length");

    float fillVal = 1.0f;
    sig_Buffer_fillWithValue(b, fillVal);
    testAssertBufferContainsValueOnly(&allocator, fillVal, b->samples,
        b->length);

    sig_Buffer_fillWithSilence(b);
    testAssertBufferContainsValueOnly(&allocator, 0.0f, b->samples, b->length);

    sig_Buffer_destroy(&allocator, b);
}

float fillWithIndices(size_t i, float_array_ptr array) {
    return (float) i;
}

void test_sig_BufferView(void) {
    size_t superLen = 1024;
    size_t viewLen = 256;
    size_t viewStart = 256;

    struct sig_Buffer* b = sig_Buffer_new(&allocator, superLen);
    sig_Buffer_fill(b, fillWithIndices);

    struct sig_Buffer* expectedViewContents =
        sig_Buffer_new(&allocator, viewLen);
    for (size_t i = 0; i < expectedViewContents->length; i++) {
        FLOAT_ARRAY(expectedViewContents->samples)[i] =
            (float) i + viewStart;
    }

    struct sig_Buffer* view = sig_BufferView_new(&allocator,
        b, viewStart, viewLen);

    TEST_ASSERT_EQUAL_size_t_MESSAGE(viewLen, view->length,
        "The BufferView should have the correct length.");

    TEST_ASSERT_EQUAL_FLOAT_ARRAY_MESSAGE(
        expectedViewContents->samples,
        view->samples,
        viewLen,
        "The subarray should contain the correct values.");
}

void test_sig_linearXFade(void) {
    float left = 0.66f;
    float right = 0.45f;
    float mix = -1.0f;
    float expected = left;
    float actual = sig_linearXFade(left, right, mix);
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(expected, actual, "Left signal only.");

    mix = 1.0f;
    expected = right;
    actual = sig_linearXFade(left, right, mix);
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(expected, actual, "Right signal only.");

    mix = 0.0f;
    expected = 0.555f;
    actual = sig_linearXFade(left, right, mix);
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(expected, actual,
        "Both signals mixed evenly.");

    mix = -0.25f;
    expected = 0.58125f;
    actual = sig_linearXFade(left, right, mix);
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(expected, actual,
        "25 percent to the left.");

    left = 0.001f;
    right = 0.01f;
    mix = -0.5f;
    expected = 0.00325f;
    actual = sig_linearXFade(left, right, mix);
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(expected, actual,
        "50 percent to the left.");

    mix = 0.5f;
    expected = 0.00775f;
    actual = sig_linearXFade(left, right, mix);
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(expected, actual,
        "50 percent to the left.");
}

void test_sig_DelayLine_linearComb_fractionalDelay(void) {
    // A delay of 1.5 samples with no feedback should split an impulse
    // evenly between the one- and two-sample delayed outputs.
    struct sig_DelayLine* delayLine = sig_DelayLine_new(&allocator, 8);
    float impulse[5] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    float expected[5] = {0.0f, 0.5f, 0.5f, 0.0f, 0.0f};
    float actual[5];

    for (size_t i = 0; i < 5; i++) {
        actual[i] = sig_DelayLine_linearComb(delayLine, impulse[i],
            1.5f, 0.0f);
    }

    TEST_ASSERT_EQUAL_FLOAT_ARRAY(expected, actual, 5);

    sig_DelayLine_destroy(&allocator, delayLine);
}

void test_sig_DelayLine_linearComb_feedback(void) {
    // A two-sample delay with a feedback gain of 0.5 should repeat
    // an impulse every two samples, halving it on each repetition.
    struct sig_DelayLine* delayLine = sig_DelayLine_new(&allocator, 8);
    float impulse[7] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    float expected[7] = {0.0f, 0.0f, 1.0f, 0.0f, 0.5f, 0.0f, 0.25f};
    float actual[7];

    for (size_t i = 0; i < 7; i++) {
        actual[i] = sig_DelayLine_linearComb(delayLine, impulse[i],
            2.0f, 0.5f);
    }

    TEST_ASSERT_EQUAL_FLOAT_ARRAY(expected, actual, 7);

    sig_DelayLine_destroy(&allocator, delayLine);
}

void test_sig_dsp_Value(void) {
    struct sig_dsp_Value* value = sig_dsp_Value_new(&allocator, context);
    value->parameters.value = 123.45f;

    // Output should contain the value parameter.
    value->signal.generate(value);
    testAssertBufferContainsValueOnly(&allocator,
        123.45f, value->outputs.main, audioSettings->blockSize);

    // Output should contain the updated value parameter.
    value->parameters.value = 1.111f;
    value->signal.generate(value);
    testAssertBufferContainsValueOnly(&allocator,
        1.111f, value->outputs.main, audioSettings->blockSize);

    // The lastSample member should have been updated.
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(FLOAT_EPSILON,
        1.111f, value->lastSample,
        "lastSample should have been updated.");

    // After multiple calls to generate(),
    // the output should continue to contain the value parameter.
    value->signal.generate(value);
    value->signal.generate(value);
    testAssertBufferContainsValueOnly(&allocator,
        1.111f, value->outputs.main, audioSettings->blockSize);

    sig_dsp_Value_destroy(&allocator, value);
}

void test_sig_dsp_ConstantValue(void) {
    struct sig_dsp_ConstantValue* constVal = sig_dsp_ConstantValue_new(
        &allocator, context, 42.0f);

    // Output should contain the value, even prior to being evaluated.
    testAssertBufferContainsValueOnly(&allocator, 42.0f,
        constVal->outputs.main, audioSettings->blockSize);

    // The output should not change.
    constVal->signal.generate(constVal);
    testAssertBufferContainsValueOnly(&allocator, 42.0f,
        constVal->outputs.main, audioSettings->blockSize);
}

void test_sig_dsp_TimedTriggerCounter(void) {
    float halfBlockSecs = (audioSettings->blockSize / 2) /
        audioSettings->sampleRate;

    // A trigger right at the beginning of the input buffer.
    float* source = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 0.0f);
    source[0] = 1.0;

    struct sig_dsp_TimedTriggerCounter* counter = sig_dsp_TimedTriggerCounter_new(&allocator, context);
    counter->inputs.source = source;
    counter->inputs.duration = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, halfBlockSecs);
    counter->inputs.count = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 1.0f);

    // The output should contain a single trigger half block size.
    // (i.e. 24 samples after we received the
    // rising edge of the input trigger)
    counter->signal.generate(counter);
    float* expected = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 0.0f);
    expected[23] = 1.0f;
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(expected, counter->outputs.main,
        audioSettings->blockSize);

    // The first trigger can happen later after the
    // "duration" has elapsed and it will be recognized
    // because it shouldn't start counting until a trigger is
    // received.
    source[0] = 0.0f;
    source[24] = 1.0f;
    counter->signal.generate(counter);
    sig_fillWithSilence(expected, audioSettings->blockSize);
    expected[47] = 1.0f;
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(expected, counter->outputs.main,
        audioSettings->blockSize);

    // When the input contains two triggers in the
    // specified duration, but we're looking for one,
    // no trigger should be output.
    sig_fillWithSilence(source, audioSettings->blockSize);
    source[1] = 1.0f;
    source[20] = 1.0f;
    counter->signal.generate(counter);
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(
        context->silence->outputs.main,
        counter->outputs.main,
        audioSettings->blockSize);

    // When we're looking for two triggers and we get two triggers,
    // one trigger should be fired.
    sig_fillWithValue(counter->inputs.count, audioSettings->blockSize,
        2.0f);
    counter->signal.generate(counter);
    sig_fillWithSilence(expected, audioSettings->blockSize);
    expected[24] = 1.0f;
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(expected, counter->outputs.main,
        audioSettings->blockSize);

    // When we're looking for two triggers and
    // the second one comes too late,
    // No triggers should be fired.
    sig_fillWithSilence(source, audioSettings->blockSize);
    source[0] = 1.0f;
    source[25] = 1.0f;
    counter->signal.generate(counter);
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(
        context->silence->outputs.main,
        counter->outputs.main,
        audioSettings->blockSize);
}

void test_sig_dsp_Mul(void) {
    struct sig_dsp_BinaryOp* gain = sig_dsp_Mul_new(&allocator, context);
    gain->inputs.left = sig_AudioBlock_newWithValue(&allocator, audioSettings,
        0.5f);
    gain->inputs.right = sig_AudioBlock_newWithValue(&allocator, audioSettings,
        440.0f);

    gain->signal.generate(gain);
    testAssertBufferContainsValueOnly(&allocator,
        220.0f, gain->outputs.main, audioSettings->blockSize);

    sig_fillWithValue(gain->inputs.left, audioSettings->blockSize, 0.0f);
    gain->signal.generate(gain);
    testAssertBufferContainsValueOnly(&allocator,
        0.0f, gain->outputs.main, audioSettings->blockSize);

    sig_fillWithValue(gain->inputs.left, audioSettings->blockSize, 2.0f);
    gain->signal.generate(gain);
    testAssertBufferContainsValueOnly(&allocator,
        880.0f, gain->outputs.main, audioSettings->blockSize);

    sig_fillWithValue(gain->inputs.left, audioSettings->blockSize, -1.0f);
    gain->signal.generate(gain);
    testAssertBufferContainsValueOnly(&allocator,
        -440.0f, gain->outputs.main, audioSettings->blockSize);

    sig_AudioBlock_destroy(&allocator, gain->inputs.left);
    sig_AudioBlock_destroy(&allocator, gain->inputs.right);
    sig_dsp_Mul_destroy(&allocator, gain);
}

void createOscInputs(struct sig_Allocator* allocator,
    struct sig_dsp_Oscillator* osc,
    float freq, float phaseOffset, float mul, float add) {

    osc->inputs.freq = sig_AudioBlock_newWithValue(allocator,
        osc->signal.audioSettings, freq);
    osc->inputs.phaseOffset = sig_AudioBlock_newWithValue(allocator,
        osc->signal.audioSettings, phaseOffset);
    osc->inputs.mul = sig_AudioBlock_newWithValue(allocator,
        osc->signal.audioSettings, mul);
    osc->inputs.add = sig_AudioBlock_newWithValue(allocator,
        osc->signal.audioSettings, add);
}

void destroyOscInputs(struct sig_Allocator* allocator,
    struct sig_dsp_Oscillator_Inputs* sineInputs) {
    allocator->impl->free(allocator, sineInputs->freq);
    allocator->impl->free(allocator, sineInputs->phaseOffset);
    allocator->impl->free(allocator, sineInputs->mul);
    allocator->impl->free(allocator, sineInputs->add);
}

void test_sig_dsp_SineOscillator(void) {
    // Generated from this program:
    /*
        #include <stddef.h>
        #include <math.h>
        #include <stdio.h>

        const float PI = 3.14159265358979323846f;
        const float TWOPI = 2.0f * PI;

        int main(int argc, char *argv[]) {
            float sr = 44100.0f;
            float freq = 440.0f;
            float phaseStep = freq / sr * TWOPI;
            float phase = 0.0f;
            for (size_t i = 0; i < 64; i++) {
                float sample = sinf(phase);
                phase = phase + phaseStep;
                printf("%.8ff, ", sample);
            }
        }
    */
    float expected[BLOCK_SIZE] = {
        0.00000000f, 0.06264833f, 0.12505053f, 0.18696144f,
        0.24813786f, 0.30833939f, 0.36732957f, 0.42487663f,
        0.48075449f, 0.53474361f, 0.58663195f, 0.63621557f,
        0.68329972f, 0.72769940f, 0.76924020f, 0.80775887f,
        0.84310418f, 0.87513721f, 0.90373212f, 0.92877656f,
        0.95017213f, 0.96783477f, 0.98169512f, 0.99169868f,
        0.99780619f, 0.99999368f, 0.99825245f, 0.99258947f,
        0.98302686f, 0.96960229f, 0.95236850f, 0.93139309f,
        0.90675867f, 0.87856185f, 0.84691346f, 0.81193781f,
        0.77377236f, 0.73256701f, 0.68848366f, 0.64169550f,
        0.59238636f, 0.54074991f, 0.48698899f, 0.43131489f,
        0.37394631f, 0.31510863f, 0.25503296f, 0.19395538f,
        0.13211580f, 0.06975718f, 0.00712451f, -0.05553614f,
        -0.11797862f, -0.17995760f, -0.24122958f, -0.30155385f,
        -0.36069342f, -0.41841593f, -0.47449467f, -0.52870923f,
        -0.58084673f, -0.63070220f, -0.67807990f, -0.72279370f
    };
    struct sig_SignalContext* mono441kContext = sig_SignalContext_new(
        &allocator, &mono441kAudioSettings);

    struct sig_dsp_Oscillator* sine = sig_dsp_SineOscillator_new(&allocator,
        mono441kContext);
    createOscInputs(&allocator, sine, 440.0f, 0.0f, 1.0f, 0.0f);

    sine->signal.generate(sine);
    for (size_t i = 0; i < BLOCK_SIZE; i++) {
        TEST_ASSERT_FLOAT_WITHIN(0.00001,
            FLOAT_ARRAY(sine->outputs.main)[i],
            FLOAT_ARRAY(expected)[i]);
    }

    destroyOscInputs(&allocator, &sine->inputs);
    sig_dsp_SineOscillator_destroy(&allocator, sine);
    sig_SignalContext_destroy(&allocator, mono441kContext);
}

void test_test_sig_dsp_SineOscillator_isOffset(void) {
    float expected[BLOCK_SIZE] = {
        1.00000000f, 1.06264830f, 1.12505054f, 1.18696141f,
        1.24813783f, 1.30833936f, 1.36732960f, 1.42487669f,
        1.48075449f, 1.53474355f, 1.58663201f, 1.63621557f,
        1.68329978f, 1.72769940f, 1.76924014f, 1.80775881f,
        1.84310412f, 1.87513721f, 1.90373206f, 1.92877650f,
        1.95017219f, 1.96783471f, 1.98169518f, 1.99169874f,
        1.99780619f, 1.99999368f, 1.99825239f, 1.99258947f,
        1.98302686f, 1.96960235f, 1.95236850f, 1.93139315f,
        1.90675867f, 1.87856185f, 1.84691346f, 1.81193781f,
        1.77377236f, 1.73256707f, 1.68848372f, 1.64169550f,
        1.59238636f, 1.54074991f, 1.48698902f, 1.43131495f,
        1.37394631f, 1.31510866f, 1.25503302f, 1.19395542f,
        1.13211584f, 1.06975722f, 1.00712454f, 0.94446385f,
        0.88202137f, 0.82004237f, 0.75877041f, 0.69844615f,
        0.63930655f, 0.58158410f, 0.52550530f, 0.47129077f,
        0.41915327f, 0.36929780f, 0.32192010f, 0.27720630f
    };

    struct sig_SignalContext* mono441kContext = sig_SignalContext_new(
        &allocator, &mono441kAudioSettings);

    struct sig_dsp_Oscillator* sine = sig_dsp_SineOscillator_new(&allocator,
        mono441kContext);
    createOscInputs(&allocator, sine, 440.0f, 0.0f, 1.0f, 1.0f);

    sine->signal.generate(sine);
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(
        expected,
        sine->outputs.main,
        sine->signal.audioSettings->blockSize);

    destroyOscInputs(&allocator, &sine->inputs);
    sig_dsp_SineOscillator_destroy(&allocator, sine);
    sig_SignalContext_destroy(&allocator, mono441kContext);
}

void test_sig_dsp_SineOscillator_accumulatesPhase(void) {
    struct sig_dsp_Oscillator* sine = sig_dsp_SineOscillator_new(&allocator,
        context);
    createOscInputs(&allocator, sine, 440.0f, 0.0f, 1.0f, 0.0f);

    // 440 Hz frequency at 48 KHz sample rate.
    float phaseStep = 0.00916667f;

    sine->signal.generate(sine);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(
        0.000001,
        phaseStep * 48.0,
        sig_osc_Oscillator_normalizedPhase(sine->state.phaseAccumulator),
        "The phase accumulator should have been incremented for each sample in the block."
    );

    sine->signal.generate(sine);
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(
        0.000001,
        phaseStep * 96.0,
        sig_osc_Oscillator_normalizedPhase(sine->state.phaseAccumulator),
        "The phase accumulator should have continued to be incremented when generating a second block."
    );

    destroyOscInputs(&allocator, &sine->inputs);
    sig_dsp_SineOscillator_destroy(&allocator, sine);
}

void test_sig_dsp_SineOscillator_phaseWrapsAt2PI(void) {
    struct sig_dsp_Oscillator* sine = sig_dsp_SineOscillator_new(&allocator,
        context);
    createOscInputs(&allocator, sine, 440.0f, 0.0f, 1.0f, 0.0f);

    sine->signal.generate(sine);
    sine->signal.generate(sine);
    sine->signal.generate(sine);

    // Three blocks of 48 samples at 440 Hz and 48 kHz are 1.32 cycles.
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(
        0.000001,
        0.32,
        sig_osc_Oscillator_normalizedPhase(sine->state.phaseAccumulator),
        "The phase accumulator should wrap around when it is greater than 1.0 (i.e. a normalized equivalent to 2*PI)."
    );

    destroyOscInputs(&allocator, &sine->inputs);
    sig_dsp_SineOscillator_destroy(&allocator, sine);
}

void testDust(struct sig_dsp_Dust* dust,
    float min, float max, int16_t expectedNumDustPerBlock) {
    dust->signal.generate(dust);

    testAssertBufferNotSilent(&allocator, dust->outputs.main,
        audioSettings->blockSize);
    testAssertBufferValuesInRange(dust->outputs.main,
        audioSettings->blockSize, min, max);
    // Signal should generate a number of non-zero samples
    // within 0.5% of the expected number (since it's random).
    testAssertGeneratedSignalContainsApproxNumNonZeroSamples(
        &dust->signal, dust->outputs.main, expectedNumDustPerBlock,
        0.005, 1500);
}

void test_sig_dsp_Dust(void) {
    int32_t expectedNumDustPerBlock = 5;
    float density = (audioSettings->sampleRate /
        audioSettings->blockSize) * expectedNumDustPerBlock;

    struct sig_dsp_Dust* dust = sig_dsp_Dust_new(&allocator, context);
    dust->inputs.density = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, density);

    // Unipolar output.
    testDust(dust, 0.0f, 1.0f, expectedNumDustPerBlock);

    // Bipolar output.
    dust->parameters.bipolar = 1.0f;
    testDust(dust, -1.0f, 1.0f, expectedNumDustPerBlock);

    allocator.impl->free(&allocator, dust->inputs.density);
    sig_dsp_Dust_destroy(&allocator, dust);
}


struct sig_test_BufferPlayer* WaveformPlayer_new(
    sig_waveform_generator waveform,
    float sampleRate, float freq, float duration) {
    struct sig_Buffer* waveformBuffer = sig_Buffer_new(&allocator,
        (size_t) (audioSettings->sampleRate * duration));

    sig_Buffer_fillWithWaveform(waveformBuffer, waveform,
        sampleRate, 0.0f, freq);

    return sig_test_BufferPlayer_new(&allocator, context,
        waveformBuffer);
}

void WaveformPlayer_destroy(struct sig_test_BufferPlayer* player) {
    sig_Buffer_destroy(&allocator, player->buffer);
    sig_test_BufferPlayer_destroy(&allocator, player);
}

void testClockDetector(struct sig_test_BufferPlayer* clockPlayer,
    float duration, float expectedFreq) {
    struct sig_dsp_ClockDetector* det = sig_dsp_ClockDetector_new(
        &allocator, context);
    det->inputs.source = clockPlayer->outputs.main;

    struct sig_dsp_Signal* signals[2] = {&clockPlayer->signal, &det->signal};
    evaluateSignals(audioSettings, signals, 2, duration);

    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.0002,
        expectedFreq,
        FLOAT_ARRAY(det->outputs.main)[0],
        "The clock's frequency should have been detected correctly.");

    float expectedBPM = expectedFreq * 60.0f;

    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.05,
        expectedBPM,
        FLOAT_ARRAY(det->outputs.bpm)[0],
        "The clock's bpm tempo should have been detected correctly.");

    sig_dsp_ClockDetector_destroy(&allocator, det);
}

void testClockDetector_SingleWaveform(sig_waveform_generator waveform,
    float bufferDuration, float clockFreq) {
    struct sig_test_BufferPlayer* clockPlayer =
        WaveformPlayer_new(waveform, audioSettings->sampleRate,
            clockFreq, bufferDuration);

    testClockDetector(clockPlayer, bufferDuration, clockFreq);

    WaveformPlayer_destroy(clockPlayer);
}

void test_sig_dsp_ClockDetector_square(void) {
    // Square wave, 2Hz for two seconds.
    testClockDetector_SingleWaveform(sig_waveform_square, 2.0f, 2.0f);
}

void test_sig_dsp_ClockDetector_sine(void) {
    // Sine wave, 10 Hz.
    testClockDetector_SingleWaveform(sig_waveform_sine, 2.0f, 10.0f);
}

void test_sig_dsp_ClockDetector_slowDown(void) {
    float bufferDuration = 2.0f;
    size_t bufferLen = (size_t) (audioSettings->sampleRate * bufferDuration);
    size_t halfBufferLen = bufferLen / 2;
    float fastSpeed = 10.0f;
    float slowSpeed = 2.0f;

    struct sig_Buffer* waveformBuffer = sig_Buffer_new(&allocator, bufferLen);

    struct sig_Buffer* fastSection = sig_BufferView_new(&allocator,
        waveformBuffer, 0, halfBufferLen);
    sig_Buffer_fillWithWaveform(fastSection, sig_waveform_square,
        audioSettings->sampleRate, 0.0f, fastSpeed);

    struct sig_Buffer* slowSection = sig_BufferView_new(&allocator,
        waveformBuffer, halfBufferLen, halfBufferLen);
    sig_Buffer_fillWithWaveform(slowSection, sig_waveform_square,
        audioSettings->sampleRate, 0.0f, slowSpeed);

    struct sig_test_BufferPlayer* clockPlayer = sig_test_BufferPlayer_new(
        &allocator, context, waveformBuffer);

    testClockDetector(clockPlayer, bufferDuration, slowSpeed);

    sig_BufferView_destroy(&allocator, fastSection);
    sig_BufferView_destroy(&allocator, slowSection);
    sig_Buffer_destroy(&allocator, waveformBuffer);
    sig_test_BufferPlayer_destroy(&allocator, clockPlayer);
}

void test_sig_dsp_ClockDetector_stop(void) {
    float bufferDuration = 122.0f;
    float clockDuration = 1.0f;
    size_t bufferLen = (size_t) (audioSettings->sampleRate * bufferDuration);
    size_t clockSectionLen = (size_t)
        (audioSettings->sampleRate * clockDuration);
    size_t silentSectionLen = (size_t)
        (audioSettings->sampleRate * (bufferDuration - clockDuration));
    float clockFreq = 10.0f;

    struct sig_Buffer* waveformBuffer = sig_Buffer_new(&allocator, bufferLen);

    struct sig_Buffer* clockSection = sig_BufferView_new(&allocator,
        waveformBuffer, 0, clockSectionLen);
    sig_Buffer_fillWithWaveform(clockSection, sig_waveform_square,
        audioSettings->sampleRate, 0.0f, clockFreq);

    struct sig_Buffer* silentSection = sig_BufferView_new(&allocator,
        waveformBuffer, clockSectionLen, silentSectionLen);
    sig_Buffer_fillWithSilence(silentSection);

    struct sig_test_BufferPlayer* clockPlayer = sig_test_BufferPlayer_new(
        &allocator, context, waveformBuffer);

    // When it no longer receives clock pulses, the detector
    // should hold on to whatever tempo it last calculated.
    testClockDetector(clockPlayer, bufferDuration, clockFreq);

    sig_BufferView_destroy(&allocator, silentSection);
    sig_BufferView_destroy(&allocator, clockSection);
    sig_test_BufferPlayer_destroy(&allocator, clockPlayer);
    sig_Buffer_destroy(&allocator, waveformBuffer);
}

void runTimedGate(struct sig_test_BufferPlayer* triggerPlayer,
    struct sig_Buffer* recBuffer, float recDuration, float gateDuration,
    float resetOnTrigger, float bipolar) {
    struct sig_dsp_TimedGate* timedGate = sig_dsp_TimedGate_new(&allocator,
        context);
    timedGate->inputs.duration = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, gateDuration);
    timedGate->inputs.trigger = triggerPlayer->outputs.main;

    timedGate->parameters.resetOnTrigger = resetOnTrigger;
    timedGate->parameters.bipolar = bipolar;

    struct sig_test_BufferRecorder* recorder = sig_test_BufferRecorder_new(
        &allocator, context, recBuffer);
    recorder->inputs.source = timedGate->outputs.main;

    struct sig_dsp_Signal* signals[3] = {
        &triggerPlayer->signal, &timedGate->signal, &recorder->signal};

    evaluateSignals(audioSettings, signals, 3, recDuration);
}


void test_sig_dsp_TimedGate_unipolar(void) {
    float recDuration = 1.0f;
    float recDurationSamples = sig_secondsToSamples(audioSettings,
        recDuration);
    float gateDuration = 0.1f;
    float gateDurationSamples = sig_secondsToSamples(audioSettings,
        gateDuration);

    // One trigger, after 10 samples have elapsed.
    struct sig_Buffer* triggerBuffer = sig_Buffer_new(&allocator,
        recDurationSamples);
    sig_Buffer_fillWithSilence(triggerBuffer);
    FLOAT_ARRAY(triggerBuffer->samples)[10] = 1.0f;
    struct sig_test_BufferPlayer* triggerPlayer = sig_test_BufferPlayer_new(
        &allocator, context, triggerBuffer);

    struct sig_Buffer* recBuffer = sig_Buffer_new(&allocator,
        recDurationSamples);

    runTimedGate(triggerPlayer, recBuffer, recDuration, gateDuration,
        0.0f, 0.0f);

    // First 9 samples, prior to the trigger, should be silent.
    struct sig_Buffer* startSection = sig_BufferView_new(&allocator,
        recBuffer, 0, 10);
    testAssertBufferIsSilent(&allocator,
        startSection->samples, startSection->length);

    // Gate should be high for the specified duration.
    struct sig_Buffer* gateSection = sig_BufferView_new(&allocator,
        recBuffer, 10, gateDurationSamples);
    testAssertBufferContainsValueOnly(&allocator, 1.0,
        gateSection->samples, gateSection->length);

    // All samples after the gate should be silent.
    size_t endSectionIdx = 10 + gateDurationSamples;
    struct sig_Buffer* endSection = sig_BufferView_new(&allocator,
        recBuffer, endSectionIdx, recBuffer->length - endSectionIdx);
    testAssertBufferIsSilent(&allocator, endSection->samples,
        endSection->length);
}

void test_sig_dsp_TimedGate_resetOnTrigger(void) {
    float recDuration = 0.3f;
    size_t recDurationSamples = sig_secondsToSamples(audioSettings,
        recDuration);
    float gateDuration = 0.1f;
    size_t gateDurationSamples = sig_secondsToSamples(audioSettings,
        gateDuration);
    size_t triggerIndices[2] = {0, (size_t) gateDurationSamples / 2};

    struct sig_Buffer* triggerBuffer = sig_Buffer_new(&allocator,
        recDurationSamples);
    sig_Buffer_fillWithSilence(triggerBuffer);
    FLOAT_ARRAY(triggerBuffer->samples)[triggerIndices[0]] = 1.0f;
    FLOAT_ARRAY(triggerBuffer->samples)[triggerIndices[1]] = 1.0f;

    struct sig_test_BufferPlayer* triggerPlayer = sig_test_BufferPlayer_new(
        &allocator, context, triggerBuffer);

    struct sig_Buffer* recBuffer = sig_Buffer_new(&allocator,
        recDurationSamples);

    runTimedGate(triggerPlayer, recBuffer, recDuration, gateDuration,
        1.0f, 0.0f);

    // The gate should open right away.
    // Halfway through the first gate, the signal should drop for one sample
    // and then reopen, staying high for gateDurationSamples.
    struct sig_Buffer* firstGate = sig_BufferView_new(&allocator,
        recBuffer, 0, triggerIndices[1]);

    testAssertBufferContainsValueOnly(&allocator, 1.0,
        firstGate->samples, firstGate->length);

    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(0.0f,
        FLOAT_ARRAY(recBuffer->samples)[triggerIndices[1]],
        "When the second trigger fires, the gate should drop to zero for one sample.");

    // The second gate should be high for the full gate duration.
    size_t secondGateStartIdx = triggerIndices[1] + 1;
    size_t secondGateLen = gateDurationSamples;
    struct sig_Buffer* secondGate = sig_BufferView_new(&allocator,
        recBuffer, secondGateStartIdx, secondGateLen);
    testAssertBufferContainsValueOnly(&allocator, 1.0,
        secondGate->samples, secondGate->length);

    // Afterwards we should have only silence.
    size_t silenceStartIdx = secondGateStartIdx + secondGateLen;
    size_t silenceLength = recBuffer->length - silenceStartIdx;
    struct sig_Buffer* silence = sig_BufferView_new(&allocator,
        recBuffer, silenceStartIdx, silenceLength);
    testAssertBufferIsSilent(&allocator, silence->samples, silence->length);
}

void test_sig_dsp_TimedGate_bipolar(void) {
    float recDuration = 0.3f;
    size_t recDurationSamples = sig_secondsToSamples(audioSettings,
        recDuration);
    float gateDuration = 0.1f;
    size_t gateDurationSamples = sig_secondsToSamples(audioSettings,
        gateDuration);

    struct sig_Buffer* triggerBuffer = sig_Buffer_new(&allocator,
        recDurationSamples);
    sig_Buffer_fillWithSilence(triggerBuffer);
    FLOAT_ARRAY(triggerBuffer->samples)[0] = 0.5f;
    FLOAT_ARRAY(triggerBuffer->samples)[gateDurationSamples] = -0.5f;
    FLOAT_ARRAY(triggerBuffer->samples)[gateDurationSamples * 2] = 0.75f;

    struct sig_test_BufferPlayer* triggerPlayer = sig_test_BufferPlayer_new(
        &allocator, context, triggerBuffer);

    struct sig_Buffer* recBuffer = sig_Buffer_new(&allocator,
        recDurationSamples);

    runTimedGate(triggerPlayer, recBuffer, recDuration, gateDuration,
        0.0f, 1.0f);

    // The gate should open right away and be positive,
    // and match the amplitude of the trigger.
    struct sig_Buffer* firstGate = sig_BufferView_new(&allocator,
        recBuffer, 0, gateDurationSamples);
    testAssertBufferContainsValueOnly(&allocator, 0.5f,
        firstGate->samples, firstGate->length);

    // The second gate should be negative and also match the amplitude
    // of the trigger.
    size_t secondGateStartIdx = gateDurationSamples;
    size_t secondGateLen = gateDurationSamples;
    struct sig_Buffer* secondGate = sig_BufferView_new(&allocator,
        recBuffer, secondGateStartIdx, secondGateLen);
    testAssertBufferContainsValueOnly(&allocator, -0.5f,
        secondGate->samples, secondGate->length);

    // The third gate should also match the gate value.
    size_t thirdGateStartIdx = gateDurationSamples * 2;
    size_t thirdGateLen = gateDurationSamples;
    struct sig_Buffer* thirdGate = sig_BufferView_new(&allocator,
        recBuffer, thirdGateStartIdx, thirdGateLen);
    testAssertBufferContainsValueOnly(&allocator, 0.75f,
        thirdGate->samples, thirdGate->length);
}

void generateAndTestListIndex(struct sig_dsp_Value* idx, float idxValue,
    struct sig_dsp_List* list, float expectedListValue) {
    idx->parameters.value = idxValue;
    idx->signal.generate(idx);
    list->signal.generate(list);
    testAssertBufferContainsValueOnly(&allocator, expectedListValue,
        list->outputs.main, audioSettings->blockSize);
}

void test_sig_dsp_List_wrapping(void) {
    struct sig_dsp_Value* idx = sig_dsp_Value_new(&allocator,
        context);

    float listItems[5] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f};
    struct sig_Buffer listBuffer = {
        .length = 5,
        .samples = listItems
    };

    struct sig_dsp_List* list = sig_dsp_List_new(&allocator, context);
    list->list = &listBuffer;
    list->inputs.index = idx->outputs.main;

    // No index rounding required.
    generateAndTestListIndex(idx, 0.0f, list, 1.0f);
    testAssertBufferContainsValueOnly(&allocator, 5.0f,
        list->outputs.length, audioSettings->blockSize);

    // Index is normalized between 0.0->1.0f,
    // so there are values at 0.0, 0.25 0.5 0.75, 1.0
    // Fractional indexes less than halfway should be rounded down.
    generateAndTestListIndex(idx, 0.12f, list, 1.0f);

    // Fractional indexes >= half should be rounded up.
    generateAndTestListIndex(idx, 0.125f, list, 2.0f);

    // Fractional indexes >= half should be rounded up.
    generateAndTestListIndex(idx, 0.25f, list, 2.0f);

    // Another even index.
    generateAndTestListIndex(idx, 0.5f, list, 3.0f);

    // Nearly the last index.
    generateAndTestListIndex(idx, 0.99f, list, 5.0f);

    // Just past the first index.
    generateAndTestListIndex(idx, 0.00001f, list, 1.0f);

    // Exactly the last index.
    generateAndTestListIndex(idx, 1.0f, list, 5.0f);

    // A slightly out of bounds index should round down to the last index.
    generateAndTestListIndex(idx, 1.1f, list, 5.0f);

    // But a larger index should wrap and round up.
    generateAndTestListIndex(idx, 1.25f, list, 2.0f);

    // Larger indices should wrap around past the beginning.
    generateAndTestListIndex(idx, 1.5f, list, 3.0f);

    // Very large indices should wrap around several times.
    generateAndTestListIndex(idx, 3.0f, list, 5.0f);

    // Negative indices should wrap around the end.
    // Note the index "shift" here: -0.25 should point
    // to the last value in the list.
    generateAndTestListIndex(idx, -0.25f, list, 5.0f);

    // But not if they're not negative enough.
    generateAndTestListIndex(idx, -0.12f, list, 1.0f);

    // Very negative indices should keep wrapping around.
    generateAndTestListIndex(idx, -1.5f, list, 5.0f);

    // Small lists should work.
    float small[2] = {1.0f, 2.0f};
    listBuffer.length = 2;
    listBuffer.samples = small;
    generateAndTestListIndex(idx, 0.0f, list, 1.0f);
    generateAndTestListIndex(idx, 1.0f, list, 2.0f);
    generateAndTestListIndex(idx, 0.5f, list, 2.0f);
    generateAndTestListIndex(idx, 0.25f, list, 1.0f);
    generateAndTestListIndex(idx, -1.0f, list, 2.0f);
    generateAndTestListIndex(idx, -0.25f, list, 1.0f);
    generateAndTestListIndex(idx, -0.5f, list, 2.0f);

    // Very small lists should work.
    float verySmall[1] = {1.0f};
    listBuffer.length = 1;
    listBuffer.samples = verySmall;
    generateAndTestListIndex(idx, 1.0f, list, 1.0f);
    generateAndTestListIndex(idx, 0.0f, list, 1.0f);
    generateAndTestListIndex(idx, 0.5f, list, 1.0f);
    generateAndTestListIndex(idx, -0.5f, list, 1.0f);
    generateAndTestListIndex(idx, -1.15f, list, 1.0f);
}

void test_sig_dsp_List_noNormalization(void) {
    struct sig_dsp_Value* idx = sig_dsp_Value_new(&allocator,
        context);

    float listItems[5] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f};
    struct sig_Buffer listBuffer = {
        .length = 5,
        .samples = listItems
    };

    struct sig_dsp_List* list = sig_dsp_List_new(&allocator, context);
    list->parameters.normalizeIndex = 0.0f;
    list->list = &listBuffer;
    list->inputs.index = idx->outputs.main;

    // No interpolation.

    // Exactly the first index.
    generateAndTestListIndex(idx, 0.0f, list, 1.0f);

    // Exactly the last index.
    generateAndTestListIndex(idx, 4.0f, list, 5.0f);

    // Wrap around.
    generateAndTestListIndex(idx, 5.0f, list, 2.0f);

    // Fractional index, round down.
    generateAndTestListIndex(idx, 5.1f, list, 2.0f);

    // Fractional index, round up.
    generateAndTestListIndex(idx, 1.8f, list, 3.0f);

    // Interpolation
    list->parameters.interpolate = 1.0f;
    generateAndTestListIndex(idx, 5.1f, list, 2.1f);

    // Wrap around, interpolation.
    generateAndTestListIndex(idx, -2.5f, list, 3.5f);
}

void test_sig_dsp_List_clamping(void) {
    struct sig_dsp_Value* idx = sig_dsp_Value_new(&allocator,
        context);

    float listItems[5] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f};
    struct sig_Buffer listBuffer = {
        .length = 5,
        .samples = listItems
    };

    struct sig_dsp_List* list = sig_dsp_List_new(&allocator, context);
    list->parameters.wrap = 0.0f;
    list->list = &listBuffer;
    list->inputs.index = idx->outputs.main;

    generateAndTestListIndex(idx, 0.0f, list, 1.0f);
    generateAndTestListIndex(idx, 0.00001f, list, 1.0f);
    generateAndTestListIndex(idx, 0.99f, list, 5.0f);
    generateAndTestListIndex(idx, 1.0f, list, 5.0f);
    generateAndTestListIndex(idx, 1.001f, list, 5.0f);
    generateAndTestListIndex(idx, 1.125f, list, 5.0f);
    generateAndTestListIndex(idx, 1.25f, list, 5.0f);
    generateAndTestListIndex(idx, 3.0f, list, 5.0f);
    generateAndTestListIndex(idx, -0.00001f, list, 1.0f);
    generateAndTestListIndex(idx, -0.99f, list, 1.0f);
    generateAndTestListIndex(idx, -1.5f, list, 1.0f);
}

void test_sig_dsp_List_interpolation(void) {
    struct sig_dsp_Value* idx = sig_dsp_Value_new(&allocator,
        context);

    float listItems[5] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f};
    struct sig_Buffer listBuffer = {
        .length = 5,
        .samples = listItems
    };

    struct sig_dsp_List* list = sig_dsp_List_new(&allocator, context);
    list->parameters.wrap = 1.0f;
    list->parameters.interpolate = 1.0f;
    list->parameters.normalizeIndex = 1.0f;
    list->list = &listBuffer;
    list->inputs.index = idx->outputs.main;

    // Start
    generateAndTestListIndex(idx, 0.0f, list, 1.0f);

    // Interpolated
    generateAndTestListIndex(idx, 0.1f, list, 1.4f);

    // Halfway
    generateAndTestListIndex(idx, 0.5f, list, 3.0f);

    // Interpolated
    generateAndTestListIndex(idx, 0.6f, list, 3.4f);

    // End
    generateAndTestListIndex(idx, 1.0f, list, 5.0f);

    // Almost end.
    generateAndTestListIndex(idx, 0.99999999999f, list, 5.0f);

    // Wrap around and interpolate. 1.1f should be the same as 0.1f
    generateAndTestListIndex(idx, 1.1f, list, 1.4f);
}

void test_sig_dsp_List_noList(void) {
    struct sig_dsp_Value* idx = sig_dsp_Value_new(&allocator,
        context);

    float empty[1] = {42.0f};  // Not so empty, because MSVC.
    struct sig_Buffer listBuffer = {
        .length = 0,
        .samples = empty
    };

    struct sig_dsp_List* list = sig_dsp_List_new(&allocator, context);
    list->inputs.index = idx->outputs.main;

    // A NULL list should return silence.
    list->signal.generate(list);
    testAssertBufferIsSilent(&allocator, list->outputs.main,
        audioSettings->blockSize);
    testAssertBufferIsSilent(&allocator, list->outputs.length,
        audioSettings->blockSize);

    // An empty list should return silence.
    list->list = &listBuffer;
    list->signal.generate(list);
    testAssertBufferIsSilent(&allocator, list->outputs.main,
        audioSettings->blockSize);
    testAssertBufferIsSilent(&allocator, list->outputs.length,
        audioSettings->blockSize);

}

void test_sig_dsp_DCBlock_AC(void) {
    struct sig_dsp_DCBlock* dcBlock = sig_dsp_DCBlock_new(&allocator,
        context);

    // Test a signal at > 5Hz. It should pass through unattenuated.
    struct sig_dsp_Oscillator* sine = sig_dsp_SineOscillator_new(
        &allocator, context);
    sine->inputs.freq = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 10.0f);
    dcBlock->inputs.source = sine->outputs.main;

    // Generate some sample blocks,
    // giving time for the filter to settle.
    for (size_t i = 0; i < 4000; i++) {
        sine->signal.generate(sine);
        dcBlock->signal.generate(dcBlock);
    }

    // The filter is probably not phase-preserving, so we can't
    // test for exact values, but we can at least check the basics.
    // TODO: Implement an FFT analysis of the output
    // to verify that the frequency content is as expected.
    testAssertBufferNotSilent(&allocator,dcBlock->outputs.main,
        context->audioSettings->blockSize);
    testAssertBufferValuesInRange(dcBlock->outputs.main,
        context->audioSettings->blockSize, -1.0f, 1.0f);
}

void test_sig_dsp_DCBlock_DC(void) {
    struct sig_dsp_DCBlock* dcBlock = sig_dsp_DCBlock_new(&allocator,
        context);

    // A steady DC signal—output should be nearly silent.
    dcBlock = sig_dsp_DCBlock_new(&allocator, context);
    struct sig_dsp_ConstantValue* constant = sig_dsp_ConstantValue_new(
        &allocator, context, 1.0f);
    dcBlock->inputs.source = constant->outputs.main;

    for (size_t i = 0; i < 4000; i++) {
        dcBlock->signal.generate(dcBlock);
    }

    testAssertSamplesBelowDB(dcBlock->outputs.main,
        -180.0f, 1.0f, context->audioSettings->blockSize);
}

void test_sig_softClip(void) {
    // Below the threshold the sample passes through unchanged.
    TEST_ASSERT_EQUAL_FLOAT(0.5f, sig_softClip(0.5f, 0.8f));
    TEST_ASSERT_EQUAL_FLOAT(-0.5f, sig_softClip(-0.5f, 0.8f));
    TEST_ASSERT_EQUAL_FLOAT(0.8f, sig_softClip(0.8f, 0.8f));

    // The response is odd symmetric.
    TEST_ASSERT_EQUAL_FLOAT(sig_softClip(1.2f, 0.8f),
        -sig_softClip(-1.2f, 0.8f));

    // Above the threshold the sample is compressed but keeps increasing.
    TEST_ASSERT_TRUE(sig_softClip(1.0f, 0.8f) > 0.8f);
    TEST_ASSERT_TRUE(sig_softClip(1.0f, 0.8f) < sig_softClip(1.2f, 0.8f));

    // Large samples approach full scale without exceeding it.
    TEST_ASSERT_TRUE(sig_softClip(100.0f, 0.8f) > 0.99f);
    TEST_ASSERT_TRUE(sig_softClip(100.0f, 0.8f) <= 1.0f);

    // The threshold is clamped to a usable range.
    TEST_ASSERT_EQUAL_FLOAT(0.5f, sig_softClip(0.5f, 1.5f));
}

void test_sig_dsp_SoftClip(void) {
    struct sig_dsp_SoftClip* softClip = sig_dsp_SoftClip_new(&allocator,
        context);
    softClip->parameters.threshold = 0.8f;

    struct sig_dsp_ConstantValue* dc = sig_dsp_ConstantValue_new(
        &allocator, context, 2.0f);
    softClip->inputs.source = dc->outputs.main;

    for (size_t i = 0; i < 4; i++) {
        dc->signal.generate(dc);
        softClip->signal.generate(softClip);
    }

    // A sample above the threshold is limited to just below full scale.
    testAssertSamplesBelowDB(softClip->outputs.main, 0.0f, 1.0f,
        audioSettings->blockSize);
    testAssertSamplesAboveDB(softClip->outputs.main, -0.1f, 1.0f,
        audioSettings->blockSize);
}

static float_array_ptr alternatingBlock(void) {
    float_array_ptr samples = sig_AudioBlock_new(&allocator, audioSettings);
    for (size_t i = 0; i < audioSettings->blockSize; i++) {
        FLOAT_ARRAY(samples)[i] = (i % 2 == 0) ? 1.0f : -1.0f;
    }

    return samples;
}

static struct sig_test_BufferPlayer* newAlternatingSource(void) {
    struct sig_Buffer* buffer = (struct sig_Buffer*) allocator.impl->malloc(
        &allocator, sizeof(struct sig_Buffer));
    buffer->length = audioSettings->blockSize;
    buffer->samples = alternatingBlock();

    return sig_test_BufferPlayer_new(&allocator, context, buffer);
}

static void generateSVF(struct sig_dsp_Signal* source,
    struct sig_dsp_SVF* svf, size_t numBlocks) {
    for (size_t i = 0; i < numBlocks; i++) {
        source->generate(source);
        svf->signal.generate(svf);
    }
}

static struct sig_dsp_SVF* newSVF(float frequency, float resonance) {
    struct sig_dsp_SVF* svf = sig_dsp_SVF_new(&allocator, context);
    svf->inputs.frequency = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, frequency);
    svf->inputs.resonance = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, resonance);

    return svf;
}

void test_sig_filter_svf_shapes(void) {
    // The shapes are weighted sums of the input (v0), band pass (v1),
    // and low pass (v2) taps, scaled by the damping k.
    float input = 1.0f;
    float band = 0.5f;
    float low = 0.25f;
    float k = 1.5f;

    TEST_ASSERT_FLOAT_WITHIN(0.0001f, input - k * band - low,
        sig_filter_svf_highPass(input, band, low, k));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, input - k * band,
        sig_filter_svf_notch(input, band, low, k));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, input - k * band - 2.0f * low,
        sig_filter_svf_peak(input, band, low, k));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, input - 2.0f * k * band,
        sig_filter_svf_allPass(input, band, low, k));
}

void test_sig_filter_SVF_generate(void) {
    struct sig_filter_SVF state;
    sig_filter_SVF_init(&state);
    sig_filter_SVF_calculateCoefficients(&state, 1000.0f, 0.5f, 44100.0f);

    // A low pass filter settles to unity gain at DC, and its band pass
    // output settles to zero.
    struct sig_filter_SVF_Taps taps;
    for (size_t i = 0; i < 4410; i++) {
        sig_filter_SVF_generate(&state, 1.0f, &taps);
    }

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, taps.low);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, taps.band);
    TEST_ASSERT_EQUAL_FLOAT(1.0f, taps.input);
}

void test_sig_filter_SVF_calculateCoefficients_atHalfSampleRate(void) {
    struct sig_filter_SVF state;
    sig_filter_SVF_init(&state);

    // A cutoff at the Nyquist frequency is clamped just below it, so the
    // tangent stays positive and finite instead of crossing its pole.
    sig_filter_SVF_calculateCoefficients(&state, 22050.0f, 0.5f, 44100.0f);

    TEST_ASSERT_TRUE(state.a1 > 0.0f);
    TEST_ASSERT_TRUE(state.a2 > 0.0f);
    TEST_ASSERT_TRUE(state.a3 > 0.0f);
    // The clamp gives a tangent of tan(pi * 0.49), about 31.82.
    TEST_ASSERT_FLOAT_WITHIN(0.5f, 31.82f, state.a2 / state.a1);
}

void test_sig_dsp_SVF_lowPass(void) {
    struct sig_dsp_SVF* svf = newSVF(1000.0f, 0.5f);
    struct sig_dsp_ConstantValue* dc = sig_dsp_ConstantValue_new(
        &allocator, context, 1.0f);
    svf->inputs.source = dc->outputs.main;

    generateSVF(&dc->signal, svf, 4000);

    // A low pass filter passes DC at unity gain.
    testAssertSamplesAboveDB(svf->outputs.low, -0.1f, 1.0f,
        audioSettings->blockSize);
}

void test_sig_dsp_SVF_lowPass_blocksHighFrequency(void) {
    struct sig_test_BufferPlayer* source = newAlternatingSource();
    struct sig_dsp_SVF* svf = newSVF(1000.0f, 0.5f);
    svf->inputs.source = source->outputs.main;

    generateSVF(&source->signal, svf, 4000);

    // A low pass filter strongly attenuates a signal at the Nyquist
    // frequency.
    testAssertSamplesBelowDB(svf->outputs.low, -30.0f, 1.0f,
        audioSettings->blockSize);
}

void test_sig_dsp_SVF_highPass(void) {
    struct sig_dsp_SVF* svf = newSVF(1000.0f, 0.5f);
    struct sig_dsp_ConstantValue* dc = sig_dsp_ConstantValue_new(
        &allocator, context, 1.0f);
    svf->inputs.source = dc->outputs.main;

    generateSVF(&dc->signal, svf, 4000);

    // A high pass filter blocks DC.
    testAssertSamplesBelowDB(svf->outputs.high, -60.0f, 1.0f,
        audioSettings->blockSize);
}

void test_sig_dsp_SVF_highPass_passesHighFrequency(void) {
    struct sig_test_BufferPlayer* source = newAlternatingSource();
    struct sig_dsp_SVF* svf = newSVF(1000.0f, 0.5f);
    svf->inputs.source = source->outputs.main;

    generateSVF(&source->signal, svf, 4000);

    // A high pass filter passes a signal at the Nyquist frequency.
    testAssertSamplesAboveDB(svf->outputs.high, -3.0f, 1.0f,
        audioSettings->blockSize);
}

void test_sig_dsp_SVF_bandPass(void) {
    struct sig_dsp_SVF* svf = newSVF(1000.0f, 0.5f);
    struct sig_dsp_ConstantValue* dc = sig_dsp_ConstantValue_new(
        &allocator, context, 1.0f);
    svf->inputs.source = dc->outputs.main;

    generateSVF(&dc->signal, svf, 4000);

    // A band pass filter blocks DC.
    testAssertSamplesBelowDB(svf->outputs.band, -60.0f, 1.0f,
        audioSettings->blockSize);
}

void test_sig_dsp_SVF_notch(void) {
    struct sig_dsp_SVF* svf = newSVF(1000.0f, 0.5f);
    struct sig_dsp_ConstantValue* dc = sig_dsp_ConstantValue_new(
        &allocator, context, 1.0f);
    svf->inputs.source = dc->outputs.main;

    generateSVF(&dc->signal, svf, 4000);

    // A notch filter passes DC at unity gain.
    testAssertSamplesAboveDB(svf->outputs.notch, -0.1f, 1.0f,
        audioSettings->blockSize);
}

void test_sig_dsp_SVF_peak(void) {
    struct sig_dsp_SVF* svf = newSVF(1000.0f, 0.5f);
    struct sig_dsp_ConstantValue* dc = sig_dsp_ConstantValue_new(
        &allocator, context, 1.0f);
    svf->inputs.source = dc->outputs.main;

    generateSVF(&dc->signal, svf, 4000);

    // The peak response has unity magnitude at DC.
    testAssertSamplesAboveDB(svf->outputs.peak, -0.1f, 1.0f,
        audioSettings->blockSize);
}

void test_sig_dsp_SVF_allPass(void) {
    struct sig_dsp_SVF* svf = newSVF(1000.0f, 0.5f);
    struct sig_dsp_ConstantValue* dc = sig_dsp_ConstantValue_new(
        &allocator, context, 1.0f);
    svf->inputs.source = dc->outputs.main;

    generateSVF(&dc->signal, svf, 4000);

    // An all pass filter passes DC at unity gain.
    testAssertSamplesAboveDB(svf->outputs.all, -0.1f, 1.0f,
        audioSettings->blockSize);
}

void test_sig_dsp_SVF_resonance(void) {
    // Drive a low pass filter at its cutoff frequency with a sine.
    // A higher resonance produces a louder output.
    struct sig_dsp_Oscillator* sine = sig_dsp_SineOscillator_new(
        &allocator, context);
    sine->inputs.freq = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 1000.0f);

    struct sig_dsp_SVF* damped = newSVF(1000.0f, 0.0f);
    damped->inputs.source = sine->outputs.main;

    struct sig_dsp_SVF* resonant = newSVF(1000.0f, 0.9f);
    resonant->inputs.source = sine->outputs.main;

    for (size_t i = 0; i < 4000; i++) {
        sine->signal.generate(sine);
        damped->signal.generate(damped);
        resonant->signal.generate(resonant);
    }

    float dampedPeak = 0.0f;
    float resonantPeak = 0.0f;
    for (size_t i = 0; i < audioSettings->blockSize; i++) {
        float dampedSample = fabsf(FLOAT_ARRAY(damped->outputs.low)[i]);
        float resonantSample = fabsf(FLOAT_ARRAY(resonant->outputs.low)[i]);
        if (dampedSample > dampedPeak) {
            dampedPeak = dampedSample;
        }
        if (resonantSample > resonantPeak) {
            resonantPeak = resonantSample;
        }
    }

    // With a resonance of 0.0 the low pass gain at the cutoff is 0.5 (-6 dB).
    TEST_ASSERT_TRUE(dampedPeak > 0.4f && dampedPeak < 0.6f);
    // With a resonance of 0.9 the low pass gain at the cutoff is 5 (+14 dB).
    TEST_ASSERT_TRUE(resonantPeak > 4.0f && resonantPeak < 6.0f);
}

void test_sig_dsp_SVF_highResonanceIsStable(void) {
    struct sig_dsp_Oscillator* sine = sig_dsp_SineOscillator_new(
        &allocator, context);
    sine->inputs.freq = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 1000.0f);

    struct sig_dsp_SVF* svf = newSVF(1000.0f, 0.99f);
    svf->inputs.source = sine->outputs.main;

    generateSVF(&sine->signal, svf, 4000);

    // The filter should be stable near maximum resonance. Its gain at the
    // centre frequency is 50 for the low, band, and high outputs, and 100 for
    // the peak output.
    testAssertBufferValuesInRange(svf->outputs.low,
        audioSettings->blockSize, -110.0f, 110.0f);
    testAssertBufferValuesInRange(svf->outputs.band,
        audioSettings->blockSize, -110.0f, 110.0f);
    testAssertBufferValuesInRange(svf->outputs.high,
        audioSettings->blockSize, -110.0f, 110.0f);
    testAssertBufferValuesInRange(svf->outputs.notch,
        audioSettings->blockSize, -110.0f, 110.0f);
    testAssertBufferValuesInRange(svf->outputs.peak,
        audioSettings->blockSize, -110.0f, 110.0f);
    testAssertBufferValuesInRange(svf->outputs.all,
        audioSettings->blockSize, -110.0f, 110.0f);
}

void test_sig_dsp_SVF_maxResonanceIsStable(void) {
    struct sig_dsp_Oscillator* sine = sig_dsp_SineOscillator_new(
        &allocator, context);
    sine->inputs.freq = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 1000.0f);

    struct sig_dsp_SVF* svf = newSVF(1000.0f, 1.0f);
    svf->inputs.source = sine->outputs.main;

    // Four seconds of a sine at the cutoff frequency.
    size_t numBlocks = (size_t) (4.0f * audioSettings->sampleRate /
        (float) audioSettings->blockSize);
    generateSVF(&sine->signal, svf, numBlocks);

    // The minimum damping keeps the resonance bounded instead of growing
    // without limit.
    float peak = 0.0f;
    for (size_t i = 0; i < audioSettings->blockSize; i++) {
        float sample = fabsf(FLOAT_ARRAY(svf->outputs.low)[i]);
        if (sample > peak) {
            peak = sample;
        }
    }
    TEST_ASSERT_TRUE(peak < 500.0f);
}

void test_sig_dsp_SVFLowPass(void) {
    struct sig_dsp_SVFLowPass* svf = sig_dsp_SVFLowPass_new(&allocator,
        context);
    svf->inputs.frequency = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 1000.0f);
    svf->inputs.resonance = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 0.5f);

    struct sig_dsp_ConstantValue* dc = sig_dsp_ConstantValue_new(
        &allocator, context, 1.0f);
    svf->inputs.source = dc->outputs.main;

    for (size_t i = 0; i < 4000; i++) {
        dc->signal.generate(dc);
        svf->signal.generate(svf);
    }

    // A low pass filter passes DC at unity gain.
    testAssertSamplesAboveDB(svf->outputs.main, -0.1f, 1.0f,
        audioSettings->blockSize);
}

void test_sig_filter_Ladder_generate(void) {
    struct sig_filter_Ladder state;
    sig_filter_Ladder_init(&state, 4);
    sig_filter_Ladder_calculateCoefficients(&state, 1000.0f, 44100.0f);

    // Each pole passes DC, and the input saturator limits the signal first.
    struct sig_filter_Ladder_Taps taps;
    for (size_t i = 0; i < 4410; i++) {
        sig_filter_Ladder_generate(&state, 1.0f, 0.0f, 0.5f, &taps);
    }

    TEST_ASSERT_FLOAT_WITHIN(0.001f, sig_fastTanhf(1.0f), taps.pole4);
}

void test_sig_filter_Ladder_calcStageInput(void) {
    struct sig_filter_Ladder state;
    sig_filter_Ladder_init(&state, 4);

    // The interpolation starts at the previous input sample and moves toward
    // the current one over the sub-steps. With no resonance or passband gain,
    // the interpolated value passes through unchanged.
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
        sig_filter_Ladder_calcStageInput(&state, 1.0f, 0.0f, 0.0f, 0.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f,
        sig_filter_Ladder_calcStageInput(&state, 1.0f, 1.0f, 0.0f, 0.0f));
}

void test_sig_filter_Ladder_calcStages(void) {
    struct sig_filter_Ladder state;
    sig_filter_Ladder_init(&state, 4);
    sig_filter_Ladder_calculateCoefficients(&state, 1000.0f, 44100.0f);

    // Each pole passes DC, so a constant input settles at unity at every pole.
    struct sig_filter_Ladder_Taps taps;
    for (size_t i = 0; i < 4410; i++) {
        sig_filter_Ladder_calcStages(&state, 1.0f, &taps);
    }

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, taps.pole1);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, taps.pole4);
}

void test_sig_dsp_Ladder_outputs(void) {
    struct sig_dsp_Ladder* ladder = sig_dsp_Ladder_new(&allocator, context);
    ladder->inputs.frequency = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 1000.0f);
    ladder->inputs.resonance = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 0.0f);

    struct sig_dsp_Oscillator* sine = sig_dsp_SineOscillator_new(
        &allocator, context);
    sine->inputs.freq = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 1000.0f);
    ladder->inputs.source = sine->outputs.main;

    for (size_t i = 0; i < 100; i++) {
        sine->signal.generate(sine);
        ladder->signal.generate(ladder);
    }

    // The ladder writes a signal to each of its three outputs.
    testAssertBufferNotSilent(&allocator, ladder->outputs.main,
        audioSettings->blockSize);
    testAssertBufferNotSilent(&allocator, ladder->outputs.twoPole,
        audioSettings->blockSize);
    testAssertBufferNotSilent(&allocator, ladder->outputs.fourPole,
        audioSettings->blockSize);
}

// The distance between two phases, wrapping around at 1.0.
float phaseDistance(float a, float b) {
    float difference = fabsf(a - b);
    return difference > 0.5f ? 1.0f - difference : difference;
}

// Advances a phase accumulator by one sample, and returns its normalized phase.
float advancePhase(uint32_t* phaseAccumulator, float frequency,
    float sampleRate) {
    sig_osc_Oscillator_accumulatePhase(phaseAccumulator, frequency,
        sampleRate);

    return sig_osc_Oscillator_normalizedPhase(*phaseAccumulator);
}

// Checks that a ratio phasor stays locked to a reference phase that runs at the
// specified frequency.
void testAssertRatioPhasorLocks(float numerator, float denominator,
    float octaves, float frequency, size_t numSamples) {
    float sampleRate = 48000.0f;
    float reference = 0.0f;
    uint32_t referenceAccumulator = 0;
    double referenceCycles = 0.0;
    double ratio = (double) numerator / (double) denominator *
        pow(2.0, (double) octaves);
    struct sig_osc_RatioPhasor phasor;
    sig_osc_RatioPhasor_init(&phasor);

    for (size_t i = 0; i < numSamples; i++) {
        float phase = sig_osc_RatioPhasor_generate(&phasor, reference,
            numerator, denominator, octaves);
        double cycles = ratio * (referenceCycles + reference);
        float expected = (float) (cycles - floor(cycles));
        TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
            phaseDistance(expected, phase));

        float previous = reference;
        reference = advancePhase(&referenceAccumulator, frequency,
            sampleRate);
        if (reference < previous) {
            referenceCycles += 1.0;
        }
    }
}

void test_sig_osc_RatioPhasor_locksToWholeRatio(void) {
    // The phasor completes three cycles for each cycle of the reference.
    testAssertRatioPhasorLocks(3.0f, 1.0f, 0.0f, 100.0f, 48000);
}

void test_sig_osc_RatioPhasor_locksAcrossReferenceCycles(void) {
    // At 2:3, the phasor completes two cycles for every three of the reference.
    testAssertRatioPhasorLocks(2.0f, 3.0f, 0.0f, 100.0f, 48000);
    testAssertRatioPhasorLocks(7.0f, 2.0f, 0.0f, 100.0f, 48000);
    testAssertRatioPhasorLocks(1.0f, 11.0f, 0.0f, 100.0f, 48000);
}

void test_sig_osc_RatioPhasor_locksWhenTransposedByOctaves(void) {
    // Transposing by whole octaves keeps the phasor locked.
    testAssertRatioPhasorLocks(2.0f, 3.0f, 1.0f, 100.0f, 48000);
    testAssertRatioPhasorLocks(3.0f, 1.0f, -2.0f, 100.0f, 48000);
    testAssertRatioPhasorLocks(1.0f, 11.0f, -1.0f, 100.0f, 48000);
}

void test_sig_osc_RatioPhasor_followReference(void) {
    struct sig_osc_RatioPhasor phasor;
    sig_osc_RatioPhasor_init(&phasor);

    // Forward, starting from 0.0.
    TEST_ASSERT_FLOAT_WITHIN(0.000001f, 0.4f,
        sig_osc_RatioPhasor_followReference(&phasor, 0.4f));
    TEST_ASSERT_FLOAT_WITHIN(0.000001f, 0.4f,
        sig_osc_RatioPhasor_followReference(&phasor, 0.8f));

    // Forward, into the next cycle.
    TEST_ASSERT_FLOAT_WITHIN(0.000001f, 0.3f,
        sig_osc_RatioPhasor_followReference(&phasor, 0.1f));

    // Backward, into the previous cycle.
    TEST_ASSERT_FLOAT_WITHIN(0.000001f, -0.2f,
        sig_osc_RatioPhasor_followReference(&phasor, 0.9f));

    // Not moving.
    TEST_ASSERT_EQUAL_FLOAT(0.0f,
        sig_osc_RatioPhasor_followReference(&phasor, 0.9f));
}

void test_sig_osc_RatioPhasor_glidesAfterRatioChange(void) {
    float sampleRate = 48000.0f;
    float frequency = 100.0f;
    float reference = 0.0f;
    uint32_t referenceAccumulator = 0;
    double referenceCycles = 0.0;
    struct sig_osc_RatioPhasor phasor;
    sig_osc_RatioPhasor_init(&phasor);
    sig_osc_RatioPhasor_calculateCoefficient(&phasor, 0.05f, sampleRate);

    // Switch from 1:1 to 2:1 a quarter of the way through a reference cycle.
    float previousPhase = 0.0f;
    size_t switchSample = 120;
    size_t glideSamples = 2400;
    size_t halfwaySample = switchSample + glideSamples / 2;
    size_t settledSample = switchSample + glideSamples;
    for (size_t i = 0; i <= settledSample; i++) {
        float numerator = i < switchSample ? 1.0f : 2.0f;
        float phase = sig_osc_RatioPhasor_generate(&phasor, reference,
            numerator, 1.0f, 0.0f);
        double cycles = numerator * (referenceCycles + reference);
        float locked = (float) (cycles - floor(cycles));

        if (i == switchSample) {
            // The phase doesn't jump, even though it's now a quarter cycle away
            // from the locked phase.
            TEST_ASSERT_TRUE(phaseDistance(previousPhase, phase) < 0.01f);
            TEST_ASSERT_TRUE(phaseDistance(locked, phase) > 0.2f);
        } else if (i == halfwaySample) {
            // Halfway through the glide, the distance has fallen by 30 dB.
            TEST_ASSERT_FLOAT_WITHIN(0.0002f, 0.25f * sqrtf(0.001f),
                phaseDistance(locked, phase));
        } else if (i == settledSample) {
            // By the end, it has fallen by 60 dB.
            TEST_ASSERT_FLOAT_WITHIN(0.0002f, 0.25f * 0.001f,
                phaseDistance(locked, phase));
        }

        previousPhase = phase;
        float previous = reference;
        reference = advancePhase(&referenceAccumulator, frequency,
            sampleRate);
        if (reference < previous) {
            referenceCycles += 1.0;
        }
    }
}

void test_sig_osc_RatioPhasor_followsWithoutLocking(void) {
    float sampleRate = 48000.0f;
    float frequency = 100.0f;
    float reference = 0.0f;
    uint32_t referenceAccumulator = 0;
    float previousReference = 0.0f;
    float previousPhase = 0.0f;
    struct sig_osc_RatioPhasor phasor;
    sig_osc_RatioPhasor_init(&phasor);

    // The phasor can't lock when the numerator isn't a whole number. It still
    // moves at the ratio, even when the reference wraps.
    for (size_t i = 0; i < 4800; i++) {
        float phase = sig_osc_RatioPhasor_generate(&phasor, reference,
            1.5f, 1.0f, 0.0f);
        if (i > 0) {
            float referenceStep = reference - previousReference;
            referenceStep -= roundf(referenceStep);
            float expected = sig_osc_Oscillator_wrapPhase(
                previousPhase + 1.5f * referenceStep);
            TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.0f,
                phaseDistance(expected, phase));
        }

        previousPhase = phase;
        previousReference = reference;
        reference = advancePhase(&referenceAccumulator, frequency,
            sampleRate);
    }
}

void test_sig_osc_RatioPhasor_followsFractionalTransposition(void) {
    float sampleRate = 48000.0f;
    float frequency = 100.0f;
    float octaves = 0.25f;
    float transposedRatio = 3.0f / 2.0f * powf(2.0f, octaves);
    float reference = 0.0f;
    uint32_t referenceAccumulator = 0;
    float previousReference = 0.0f;
    float previousPhase = 0.0f;
    struct sig_osc_RatioPhasor phasor;
    sig_osc_RatioPhasor_init(&phasor);

    // The phasor can't lock when it's transposed by part of an octave. It still
    // moves at the transposed ratio.
    for (size_t i = 0; i < 4800; i++) {
        float phase = sig_osc_RatioPhasor_generate(&phasor, reference,
            3.0f, 2.0f, octaves);
        if (i > 0) {
            float referenceStep = reference - previousReference;
            referenceStep -= roundf(referenceStep);
            float expected = sig_osc_Oscillator_wrapPhase(
                previousPhase + transposedRatio * referenceStep);
            TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.0f,
                phaseDistance(expected, phase));
        }

        previousPhase = phase;
        previousReference = reference;
        reference = advancePhase(&referenceAccumulator, frequency,
            sampleRate);
    }
}

void test_sig_osc_RatioPhasor_followsDenominatorBelowOne(void) {
    float sampleRate = 48000.0f;
    float reference = 0.0f;
    uint32_t referenceAccumulator = 0;
    float previousReference = 0.0f;
    float previousPhase = 0.0f;
    struct sig_osc_RatioPhasor phasor;
    sig_osc_RatioPhasor_init(&phasor);

    // The phasor can't lock when the denominator is below 1.0. It still moves
    // at the ratio.
    for (size_t i = 0; i < 48000; i++) {
        float phase = sig_osc_RatioPhasor_generate(&phasor, reference,
            1.0f, 0.5f, 0.0f);
        if (i > 0) {
            float referenceStep = reference - previousReference;
            referenceStep -= roundf(referenceStep);
            float expected = sig_osc_Oscillator_wrapPhase(
                previousPhase + 2.0f * referenceStep);
            TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.0f,
                phaseDistance(expected, phase));
        }

        previousPhase = phase;
        previousReference = reference;
        reference = advancePhase(&referenceAccumulator, 100.0f, sampleRate);
    }
}

void test_sig_osc_RatioPhasor_locksToBackwardReference(void) {
    float sampleRate = 48000.0f;
    float reference = 0.0f;
    uint32_t referenceAccumulator = 0;
    double referenceCycles = 0.0;
    struct sig_osc_RatioPhasor phasor;
    sig_osc_RatioPhasor_init(&phasor);

    // When the reference runs backward, the phasor does too.
    for (size_t i = 0; i < 4800; i++) {
        float phase = sig_osc_RatioPhasor_generate(&phasor, reference,
            2.0f, 3.0f, 0.0f);
        double cycles = (2.0 / 3.0) * (referenceCycles + reference);
        float expected = (float) (cycles - floor(cycles));
        TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
            phaseDistance(expected, phase));

        float previous = reference;
        reference = advancePhase(&referenceAccumulator, -100.0f, sampleRate);
        if (reference > previous) {
            referenceCycles -= 1.0;
        }
    }
}

void test_sig_osc_RatioPhasor_realignsAfterDenominatorChange(void) {
    float sampleRate = 48000.0f;
    float frequency = 100.0f;
    size_t cycleLength = 480;
    float reference = 0.0f;
    uint32_t referenceAccumulator = 0;
    struct sig_osc_RatioPhasor steady;
    struct sig_osc_RatioPhasor changed;
    sig_osc_RatioPhasor_init(&steady);
    sig_osc_RatioPhasor_init(&changed);

    // Two phasors follow the same reference at 1:4. One changes to 1:3 for
    // three reference cycles, then returns to 1:4.
    size_t changeSample = 5 * cycleLength;
    size_t returnSample = changeSample + 3 * cycleLength;
    size_t numSamples = returnSample + 8 * cycleLength;
    for (size_t i = 0; i < numSamples; i++) {
        float denominator = i >= changeSample && i < returnSample ?
            3.0f : 4.0f;
        float steadyPhase = sig_osc_RatioPhasor_generate(&steady, reference,
            1.0f, 4.0f, 0.0f);
        float changedPhase = sig_osc_RatioPhasor_generate(&changed,
            reference, 1.0f, denominator, 0.0f);

        // The phasors should be aligned whenever they have the same ratio.
        if (i < changeSample || i >= returnSample) {
            TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
                phaseDistance(steadyPhase, changedPhase));
        }

        reference = advancePhase(&referenceAccumulator, frequency,
            sampleRate);
    }
}

void test_sig_osc_RatioPhasor_followsRatioChangesWithinABlock(void) {
    float sampleRate = 48000.0f;
    float frequency = 1000.0f;
    float reference = 0.0f;
    float previousReference = 0.0f;
    float previousPhase = 0.0f;
    uint32_t referenceAccumulator = 0;
    int64_t referenceCycles = 0;
    struct sig_osc_RatioPhasor phasor;
    sig_osc_RatioPhasor_init(&phasor);

    // Each row contains a numerator, a denominator, and a number of octaves.
    float ratios[9][3] = {
        {1.0f, 1.0f, 0.0f},
        {2.0f, 1.0f, 0.0f},
        {2.0f, 3.0f, 0.0f},
        {2.0f, 3.0f, 1.0f},
        {2.0f, 3.0f, -1.0f},
        {3.0f, 2.0f, -1.0f},
        {3.0f, 2.0f, 0.5f},
        {1.0f, 4.0f, 0.5f},
        {1.0f, 4.0f, 0.0f}
    };

    // Change the ratio on every sample.
    for (size_t i = 0; i < 1440; i++) {
        float numerator = ratios[i % 9][0];
        float denominator = ratios[i % 9][1];
        float octaves = ratios[i % 9][2];
        float phase = sig_osc_RatioPhasor_generate(&phasor, reference,
            numerator, denominator, octaves);
        double ratio = (double) numerator / (double) denominator *
            pow(2.0, (double) octaves);

        if (octaves == roundf(octaves)) {
            // With whole octaves, the phasor is locked. The period is the
            // denominator, doubled for each octave down.
            int64_t period = (int64_t) denominator;
            if (octaves < 0.0f) {
                period <<= (int64_t) -octaves;
            }
            double cycles = ratio * ((double) (referenceCycles % period) +
                (double) reference);
            float expected = (float) (cycles - floor(cycles));
            TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
                phaseDistance(expected, phase));
        } else {
            // With part of an octave, the phasor moves at the ratio without
            // locking.
            float referenceStep = reference - previousReference;
            referenceStep -= roundf(referenceStep);
            float expected = sig_osc_Oscillator_wrapPhase(
                previousPhase + (float) ratio * referenceStep);
            TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.0f,
                phaseDistance(expected, phase));
        }

        previousPhase = phase;
        previousReference = reference;
        reference = advancePhase(&referenceAccumulator, frequency,
            sampleRate);
        if (reference < previousReference) {
            referenceCycles++;
        }
    }
}

void test_sig_osc_RatioPhasor_isAccurateWithoutLocking(void) {
    float sampleRate = 48000.0f;
    float octaves = 0.5f;
    float reference = 0.0f;
    float previousPhase = 0.0f;
    uint32_t referenceAccumulator = 0;
    double cycles = 0.0;
    struct sig_osc_RatioPhasor phasor;
    sig_osc_RatioPhasor_init(&phasor);

    // In 200 seconds, a 0.5 Hz reference completes 100 cycles. At 1:64 and up
    // half an octave, the phasor completes 100 / 64 * sqrt(2).
    size_t numSamples = 9600000;
    for (size_t i = 0; i <= numSamples; i++) {
        float phase = sig_osc_RatioPhasor_generate(&phasor, reference, 1.0f,
            64.0f, octaves);
        double step = (double) phase - (double) previousPhase;
        cycles += step - round(step);
        previousPhase = phase;
        reference = advancePhase(&referenceAccumulator, 0.5f, sampleRate);
    }

    TEST_ASSERT_FLOAT_WITHIN(0.003f, 100.0f / 64.0f * sqrtf(2.0f),
        (float) cycles);
}

void test_sig_osc_RatioPhasor_limitsFrequency(void) {
    float sampleRate = 48000.0f;
    float maxFrequency = 20000.0f;
    float reference = 0.0f;
    uint32_t referenceAccumulator = 0;
    float previousPhase = 0.0f;
    struct sig_osc_RatioPhasor phasor;
    sig_osc_RatioPhasor_init(&phasor);
    sig_osc_RatioPhasor_setMaxFrequency(&phasor, maxFrequency, sampleRate);

    // At 523:1 and up five octaves, the phasor would run at about 1.7 MHz
    // without a limit.
    for (size_t i = 0; i < 4800; i++) {
        float phase = sig_osc_RatioPhasor_generate(&phasor, reference,
            523.0f, 1.0f, 5.0f);
        if (i > 0) {
            float step = phase - previousPhase;
            if (step < 0.0f) {
                step += 1.0f;
            }
            TEST_ASSERT_FLOAT_WITHIN(0.00001f, maxFrequency / sampleRate,
                step);
        }

        previousPhase = phase;
        reference = advancePhase(&referenceAccumulator, 100.0f, sampleRate);
    }
}

void test_sig_osc_RatioPhasor_limitsToNyquistByDefault(void) {
    float sampleRate = 48000.0f;
    float reference = 0.0f;
    uint32_t referenceAccumulator = 0;
    float previousPhase = 0.0f;
    struct sig_osc_RatioPhasor phasor;
    sig_osc_RatioPhasor_init(&phasor);

    // By default, the phasor is limited to half a cycle per sample.
    for (size_t i = 0; i < 480; i++) {
        float phase = sig_osc_RatioPhasor_generate(&phasor, reference,
            523.0f, 1.0f, 5.0f);
        if (i > 0) {
            TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.5f,
                phaseDistance(previousPhase, phase));
        }

        previousPhase = phase;
        reference = advancePhase(&referenceAccumulator, 100.0f, sampleRate);
    }
}

void test_sig_osc_PeakFrequency_measuresPhaseRate(void) {
    float sampleRate = 48000.0f;
    float phase = 0.0f;
    uint32_t phaseAccumulator = 0;
    struct sig_osc_PeakFrequency peak;
    sig_osc_PeakFrequency_init(&peak);
    sig_osc_PeakFrequency_calculateCoefficient(&peak, 0.05f, sampleRate);

    // The phase ramps at a steady 1 kHz.
    for (size_t i = 0; i < 4800; i++) {
        float frequency = sig_osc_PeakFrequency_generate(&peak, phase,
            sampleRate);
        if (i > 0) {
            TEST_ASSERT_FLOAT_WITHIN(0.5f, 1000.0f, frequency);
        }
        phase = advancePhase(&phaseAccumulator, 1000.0f, sampleRate);
    }
}

void test_sig_osc_PeakFrequency_holdsAndReleasesPeak(void) {
    float sampleRate = 48000.0f;
    float release = 0.3f;
    size_t releaseSamples = 14400;
    size_t slowSample = 2400;
    float phase = 0.0f;
    uint32_t phaseAccumulator = 0;
    struct sig_osc_PeakFrequency peak;
    sig_osc_PeakFrequency_init(&peak);
    sig_osc_PeakFrequency_calculateCoefficient(&peak, release, sampleRate);

    // When the phase slows from 1 kHz to 10 Hz, the peak falls by 30 dB in half
    // the release time. It stops falling at 10 Hz.
    for (size_t i = 0; i <= slowSample + releaseSamples; i++) {
        float frequency = i < slowSample ? 1000.0f : 10.0f;
        float result = sig_osc_PeakFrequency_generate(&peak, phase,
            sampleRate);
        if (i == slowSample + releaseSamples / 2) {
            TEST_ASSERT_FLOAT_WITHIN(0.1f, 1000.0f * sqrtf(0.001f), result);
        } else if (i == slowSample + releaseSamples) {
            TEST_ASSERT_FLOAT_WITHIN(0.1f, 10.0f, result);
        }
        phase = advancePhase(&phaseAccumulator, frequency, sampleRate);
    }
}

void test_sig_detent(void) {
    // Values within the tolerance snap to the nearest whole number.
    TEST_ASSERT_EQUAL_FLOAT(0.0f, sig_detent(0.004f, 0.005f));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, sig_detent(-0.004f, 0.005f));
    TEST_ASSERT_EQUAL_FLOAT(2.0f, sig_detent(1.996f, 0.005f));
    TEST_ASSERT_EQUAL_FLOAT(-3.0f, sig_detent(-3.003f, 0.005f));

    // Other values don't change.
    TEST_ASSERT_EQUAL_FLOAT(0.006f, sig_detent(0.006f, 0.005f));
    TEST_ASSERT_EQUAL_FLOAT(-1.5f, sig_detent(-1.5f, 0.005f));
    TEST_ASSERT_EQUAL_FLOAT(2.25f, sig_detent(2.25f, 0.005f));
}

void test_sig_dsp_Detent(void) {
    struct sig_dsp_Detent* snap = sig_dsp_Detent_new(&allocator, context);
    float_array_ptr source = sig_AudioBlock_new(&allocator, audioSettings);
    snap->inputs.source = source;
    snap->parameters.tolerance = 0.01f;

    // Only samples within the tolerance snap to a whole number.
    float values[4] = {0.995f, 1.5f, -2.008f, 0.02f};
    float expected[4] = {1.0f, 1.5f, -2.0f, 0.02f};
    for (size_t i = 0; i < audioSettings->blockSize; i++) {
        FLOAT_ARRAY(source)[i] = values[i % 4];
    }

    snap->signal.generate(snap);

    for (size_t i = 0; i < audioSettings->blockSize; i++) {
        TEST_ASSERT_EQUAL_FLOAT(expected[i % 4],
            FLOAT_ARRAY(snap->outputs.main)[i]);
    }

    sig_dsp_Detent_destroy(&allocator, snap);
}

void test_sig_dsp_Phasor(void) {
    float frequency = 440.0f;
    struct sig_dsp_Phasor* phasor = sig_dsp_Phasor_new(&allocator, context);
    phasor->inputs.frequency = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, frequency);

    // The phase ramps from 0.0, wraps at 1.0, and continues across blocks.
    for (size_t block = 0; block < 4; block++) {
        phasor->signal.generate(phasor);
        for (size_t i = 0; i < audioSettings->blockSize; i++) {
            double cycles = (double) (block * audioSettings->blockSize + i) *
                frequency / audioSettings->sampleRate;
            float expected = (float) (cycles - floor(cycles));
            TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, phaseDistance(expected,
                FLOAT_ARRAY(phasor->outputs.main)[i]));
        }
    }

    sig_dsp_Phasor_destroy(&allocator, phasor);
}

// Returns the number of cycles that a phasor completes in a number of samples.
double phasorCyclesAtFrequency(float frequency, size_t numSamples) {
    struct sig_dsp_Phasor* phasor = sig_dsp_Phasor_new(&allocator, context);
    phasor->inputs.frequency = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, frequency);
    size_t blockSize = audioSettings->blockSize;
    double cycles = 0.0;
    float previous = 0.0f;

    for (size_t block = 0; block < numSamples / blockSize; block++) {
        phasor->signal.generate(phasor);
        for (size_t i = 0; i < blockSize; i++) {
            float phase = FLOAT_ARRAY(phasor->outputs.main)[i];
            double step = (double) phase - (double) previous;
            cycles += step - round(step);
            previous = phase;
        }
    }

    sig_dsp_Phasor_destroy(&allocator, phasor);

    return cycles;
}

void test_sig_dsp_Phasor_isAccurateAtLowFrequencies(void) {
    // At 0.01 Hz, one cycle takes 100 seconds. Generate an extra block, because
    // the first output is the starting phase.
    size_t blockSize = audioSettings->blockSize;
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f,
        (float) phasorCyclesAtFrequency(0.01f, 4800000 + blockSize));

    // The phase increment is rounded on every sample. Over 48,000,000 samples,
    // this adds up to an error of at most 0.0112 cycles.
    TEST_ASSERT_FLOAT_WITHIN(0.012f, 1.0f,
        (float) phasorCyclesAtFrequency(0.001f, 48000000 + blockSize));
}

void test_sig_dsp_Phasor_runsBackward(void) {
    struct sig_dsp_Phasor* phasor = sig_dsp_Phasor_new(&allocator, context);
    phasor->inputs.frequency = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, -1.0f);
    size_t blockSize = audioSettings->blockSize;
    size_t numWraps = 0;
    float previous = 0.0f;

    // At -1 Hz, the phase falls through ten cycles in ten seconds. It wraps
    // from 0.0 to just below 1.0.
    for (size_t block = 0; block < 480000 / blockSize; block++) {
        phasor->signal.generate(phasor);
        for (size_t i = 0; i < blockSize; i++) {
            float phase = FLOAT_ARRAY(phasor->outputs.main)[i];
            TEST_ASSERT_TRUE(phase >= 0.0f);
            TEST_ASSERT_TRUE(phase < 1.0f);
            if (phase > previous) {
                numWraps++;
            }
            previous = phase;
        }
    }
    TEST_ASSERT_EQUAL_size_t(10, numWraps);

    sig_dsp_Phasor_destroy(&allocator, phasor);
}

void test_sig_dsp_RatioPhasor(void) {
    float frequency = 100.0f;
    struct sig_dsp_Phasor* reference = sig_dsp_Phasor_new(&allocator,
        context);
    reference->inputs.frequency = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, frequency);

    struct sig_dsp_Value* numerator = sig_dsp_Value_new(&allocator, context);
    numerator->parameters.value = 2.0f;
    struct sig_dsp_RatioPhasor* phasor = sig_dsp_RatioPhasor_new(&allocator,
        context);
    phasor->inputs.reference = reference->outputs.main;
    phasor->inputs.numerator = numerator->outputs.main;
    phasor->inputs.denominator = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 3.0f);
    phasor->parameters.glide = 0.05f;

    // The phasor stays locked at 2:3 across blocks.
    size_t numBlocks = 100;
    double referenceCycles = 0.0;
    float previousReference = 0.0f;
    float previousPhase = 0.0f;
    for (size_t block = 0; block < numBlocks * 2; block++) {
        if (block == numBlocks) {
            numerator->parameters.value = 5.0f;
        }

        reference->signal.generate(reference);
        numerator->signal.generate(numerator);
        phasor->signal.generate(phasor);

        for (size_t i = 0; i < audioSettings->blockSize; i++) {
            float referencePhase = FLOAT_ARRAY(reference->outputs.main)[i];
            if (referencePhase < previousReference) {
                referenceCycles += 1.0;
            }
            previousReference = referencePhase;

            float phase = FLOAT_ARRAY(phasor->outputs.main)[i];
            if (block < numBlocks) {
                double cycles = 2.0 / 3.0 * (referenceCycles + referencePhase);
                float expected = (float) (cycles - floor(cycles));
                TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
                    phaseDistance(expected, phase));
            } else if (block == numBlocks && i == 0) {
                // The phase doesn't jump when the numerator changes.
                TEST_ASSERT_TRUE(phaseDistance(previousPhase, phase) < 0.01f);
            }
            previousPhase = phase;
        }
    }

    sig_dsp_RatioPhasor_destroy(&allocator, phasor);
    sig_dsp_Phasor_destroy(&allocator, reference);
}

void test_sig_dsp_RatioPhasor_transposesByOctaves(void) {
    float frequency = 100.0f;
    struct sig_dsp_Phasor* reference = sig_dsp_Phasor_new(&allocator,
        context);
    reference->inputs.frequency = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, frequency);

    struct sig_dsp_RatioPhasor* phasor = sig_dsp_RatioPhasor_new(&allocator,
        context);
    phasor->inputs.reference = reference->outputs.main;
    phasor->inputs.numerator = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 2.0f);
    phasor->inputs.denominator = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 3.0f);
    phasor->inputs.octaves = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 1.0f);

    // Transposing 2:3 up an octave locks the phasor at 4:3.
    double referenceCycles = 0.0;
    float previousReference = 0.0f;
    for (size_t block = 0; block < 100; block++) {
        reference->signal.generate(reference);
        phasor->signal.generate(phasor);

        for (size_t i = 0; i < audioSettings->blockSize; i++) {
            float referencePhase = FLOAT_ARRAY(reference->outputs.main)[i];
            if (referencePhase < previousReference) {
                referenceCycles += 1.0;
            }
            previousReference = referencePhase;

            double cycles = 4.0 / 3.0 * (referenceCycles + referencePhase);
            float expected = (float) (cycles - floor(cycles));
            TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, phaseDistance(expected,
                FLOAT_ARRAY(phasor->outputs.main)[i]));
        }
    }

    sig_dsp_RatioPhasor_destroy(&allocator, phasor);
    sig_dsp_Phasor_destroy(&allocator, reference);
}

void test_sig_dsp_RatioPhasor_limitsFrequency(void) {
    float maxFrequency = 10000.0f;
    struct sig_dsp_Phasor* reference = sig_dsp_Phasor_new(&allocator,
        context);
    reference->inputs.frequency = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 100.0f);

    struct sig_dsp_RatioPhasor* phasor = sig_dsp_RatioPhasor_new(&allocator,
        context);
    phasor->inputs.reference = reference->outputs.main;
    phasor->inputs.numerator = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 523.0f);
    phasor->inputs.octaves = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 5.0f);
    phasor->parameters.maxFrequency = maxFrequency;

    // Without a limit, the phasor would run at about 1.7 MHz.
    float expectedStep = maxFrequency / audioSettings->sampleRate;
    float previousPhase = 0.0f;
    for (size_t block = 0; block < 4; block++) {
        reference->signal.generate(reference);
        phasor->signal.generate(phasor);

        for (size_t i = 0; i < audioSettings->blockSize; i++) {
            float phase = FLOAT_ARRAY(phasor->outputs.main)[i];
            if (block > 0 || i > 0) {
                float step = phase - previousPhase;
                if (step < 0.0f) {
                    step += 1.0f;
                }
                TEST_ASSERT_FLOAT_WITHIN(0.00001f, expectedStep, step);
            }
            previousPhase = phase;
        }
    }

    sig_dsp_RatioPhasor_destroy(&allocator, phasor);
    sig_dsp_Phasor_destroy(&allocator, reference);
}

void test_sig_dsp_WavetableReader(void) {
    struct sig_Buffer* sineTable = newSineTable(4096);
    struct sig_dsp_Phasor* phasor = sig_dsp_Phasor_new(&allocator, context);
    phasor->inputs.frequency = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 440.0f);

    struct sig_dsp_WavetableReader* reader = sig_dsp_WavetableReader_new(
        &allocator, context);
    reader->wavetable = sineTable;
    reader->inputs.phase = phasor->outputs.main;
    reader->inputs.phaseOffset = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 0.25f);
    reader->inputs.mul = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 0.5f);
    reader->inputs.add = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 0.1f);

    // The phase offset is added before reading the table. The gain and offset
    // are applied afterwards.
    for (size_t block = 0; block < 4; block++) {
        phasor->signal.generate(phasor);
        reader->signal.generate(reader);
        for (size_t i = 0; i < audioSettings->blockSize; i++) {
            float phase = FLOAT_ARRAY(phasor->outputs.main)[i];
            float expected = 0.5f * sinf(sig_TWOPI * (phase + 0.25f)) + 0.1f;
            TEST_ASSERT_FLOAT_WITHIN(0.001f, expected,
                FLOAT_ARRAY(reader->outputs.main)[i]);
        }
    }

    sig_dsp_WavetableReader_destroy(&allocator, reader);
    sig_dsp_Phasor_destroy(&allocator, phasor);
    sig_Buffer_destroy(&allocator, sineTable);
}

void test_sig_dsp_AdditiveWavetableBankReader(void) {
    struct sig_AdditiveWavetableBank* bank = newStandardWavetableBank(10,
        2048, 20.0f, 20000.0f, sig_HarmonicTaper_NONE);
    float sawIndex = sig_osc_WavetableBank_tableIndex(
        sig_StandardWaveform_SAW, sig_StandardWaveform_COUNT);
    struct sig_dsp_Value* frequency = sig_dsp_Value_new(&allocator, context);
    struct sig_dsp_Phasor* phasor = sig_dsp_Phasor_new(&allocator, context);
    phasor->inputs.frequency = frequency->outputs.main;

    struct sig_dsp_AdditiveWavetableBankReader* reader =
        sig_dsp_AdditiveWavetableBankReader_new(&allocator, context);
    reader->wavetables = bank;
    reader->inputs.phase = phasor->outputs.main;
    reader->inputs.tableIndex = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, sawIndex);

    // The output is band-limited for the phase's current frequency, even when
    // it falls or is negative.
    float frequencies[6] = {100.0f, 5000.0f, 1234.0f, 30.0f, 15000.0f,
        -440.0f};
    for (size_t f = 0; f < 6; f++) {
        frequency->parameters.value = frequencies[f];
        float level = sig_AdditiveWavetableBank_levelForFrequency(bank,
            frequencies[f]);
        for (size_t block = 0; block < 4; block++) {
            frequency->signal.generate(frequency);
            phasor->signal.generate(phasor);
            reader->signal.generate(reader);
            // A new frequency first affects the phase on the second sample.
            for (size_t i = block == 0 ? 1 : 0; i < audioSettings->blockSize;
                i++) {
                float phase = FLOAT_ARRAY(phasor->outputs.main)[i];
                float expected = sig_AdditiveWavetableBank_readLinearAtPhase(
                    bank, level, (float) sig_StandardWaveform_SAW, phase);
                TEST_ASSERT_FLOAT_WITHIN(0.001f, expected,
                    FLOAT_ARRAY(reader->outputs.main)[i]);
            }
        }
    }

    sig_dsp_AdditiveWavetableBankReader_destroy(&allocator, reader);
    sig_dsp_Phasor_destroy(&allocator, phasor);
    sig_AdditiveWavetableBank_destroy(&allocator, bank);
}

// Measures the mean output of a carrier whose phase is modulated by a sine,
// with both following the same phasor. The modulator changes from 2:1 to 1:1
// partway through a cycle, and the mean is measured after its glide has
// finished.
float meanOfPhaseLockedModulation(struct sig_AdditiveWavetableBank* bank,
    struct sig_Buffer* sineTable, float tableIndex, float index) {
    float frequency = 50.0f;
    struct sig_dsp_Phasor* phasor = sig_dsp_Phasor_new(&allocator, context);
    phasor->inputs.frequency = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, frequency);

    struct sig_dsp_Value* numerator = sig_dsp_Value_new(&allocator, context);
    numerator->parameters.value = 2.0f;
    struct sig_dsp_RatioPhasor* ratio = sig_dsp_RatioPhasor_new(&allocator,
        context);
    ratio->inputs.reference = phasor->outputs.main;
    ratio->inputs.numerator = numerator->outputs.main;
    ratio->parameters.glide = 0.05f;

    struct sig_dsp_WavetableReader* modulator = sig_dsp_WavetableReader_new(
        &allocator, context);
    modulator->wavetable = sineTable;
    modulator->inputs.phase = ratio->outputs.main;
    modulator->inputs.mul = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, index);

    struct sig_dsp_AdditiveWavetableBankReader* carrier =
        sig_dsp_AdditiveWavetableBankReader_new(&allocator, context);
    carrier->wavetables = bank;
    carrier->inputs.phase = phasor->outputs.main;
    carrier->inputs.phaseOffset = modulator->outputs.main;
    carrier->inputs.tableIndex = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, tableIndex);
    carrier->parameters.peakRelease = 1.0f;

    size_t blocksPerSecond = (size_t) (audioSettings->sampleRate /
        (float) audioSettings->blockSize);
    size_t blocksPerQuarterCycle = (size_t) (audioSettings->sampleRate /
        (4.0f * frequency * (float) audioSettings->blockSize));
    size_t switchBlock = blocksPerSecond / 2 + blocksPerQuarterCycle;
    double sum = 0.0;
    size_t numSamples = 0;
    for (size_t block = 0; block < blocksPerSecond * 2; block++) {
        if (block == switchBlock) {
            numerator->parameters.value = 1.0f;
        }

        phasor->signal.generate(phasor);
        numerator->signal.generate(numerator);
        ratio->signal.generate(ratio);
        modulator->signal.generate(modulator);
        carrier->signal.generate(carrier);

        if (block >= blocksPerSecond) {
            for (size_t i = 0; i < audioSettings->blockSize; i++) {
                sum += FLOAT_ARRAY(carrier->outputs.main)[i];
                numSamples++;
            }
        }
    }

    sig_dsp_AdditiveWavetableBankReader_destroy(&allocator, carrier);
    sig_dsp_WavetableReader_destroy(&allocator, modulator);
    sig_dsp_RatioPhasor_destroy(&allocator, ratio);
    sig_dsp_Phasor_destroy(&allocator, phasor);

    return (float) (sum / (double) numSamples);
}

void test_sig_dsp_AdditiveWavetableBankReader_holdsPeak(void) {
    struct sig_AdditiveWavetableBank* bank = newStandardWavetableBank(10,
        2048, 20.0f, 20000.0f, sig_HarmonicTaper_NONE);
    float sawIndex = sig_osc_WavetableBank_tableIndex(
        sig_StandardWaveform_SAW, sig_StandardWaveform_COUNT);
    struct sig_dsp_Value* frequency = sig_dsp_Value_new(&allocator, context);
    struct sig_dsp_Phasor* phasor = sig_dsp_Phasor_new(&allocator, context);
    phasor->inputs.frequency = frequency->outputs.main;

    struct sig_dsp_AdditiveWavetableBankReader* reader =
        sig_dsp_AdditiveWavetableBankReader_new(&allocator, context);
    reader->wavetables = bank;
    reader->inputs.phase = phasor->outputs.main;
    reader->inputs.tableIndex = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, sawIndex);
    reader->parameters.peakRelease = 10.0f;

    // With a long release time, the output stays band-limited for the peak
    // frequency after the phase slows down.
    float peakFrequency = 5000.0f;
    float level = sig_AdditiveWavetableBank_levelForFrequency(bank,
        peakFrequency);
    for (size_t block = 0; block < 4; block++) {
        frequency->parameters.value = block < 2 ? peakFrequency : 100.0f;
        frequency->signal.generate(frequency);
        phasor->signal.generate(phasor);
        reader->signal.generate(reader);
        // The frequency can't be measured until the second sample.
        for (size_t i = block == 0 ? 1 : 0; i < audioSettings->blockSize;
            i++) {
            float phase = FLOAT_ARRAY(phasor->outputs.main)[i];
            float expected = sig_AdditiveWavetableBank_readLinearAtPhase(
                bank, level, (float) sig_StandardWaveform_SAW, phase);
            TEST_ASSERT_FLOAT_WITHIN(0.001f, expected,
                FLOAT_ARRAY(reader->outputs.main)[i]);
        }
    }

    sig_dsp_AdditiveWavetableBankReader_destroy(&allocator, reader);
    sig_dsp_Phasor_destroy(&allocator, phasor);
    sig_AdditiveWavetableBank_destroy(&allocator, bank);
}

void test_sig_dsp_RatioPhasor_phaseModulationHasNoDC(void) {
    struct sig_AdditiveWavetableBank* bank = newStandardWavetableBank(10,
        2048, 20.0f, 2000.0f, sig_HarmonicTaper_LANCZOS);
    struct sig_Buffer* sineTable = newSineTable(2048);
    float shapes[2] = {
        sig_osc_WavetableBank_tableIndex(sig_StandardWaveform_SINE,
            sig_StandardWaveform_COUNT),
        sig_osc_WavetableBank_tableIndex(sig_StandardWaveform_SQUARE,
            sig_StandardWaveform_COUNT)
    };
    float indices[2] = {0.3f, 0.45f};

    // When a carrier and modulator run independently at 1:1, phase modulation
    // can produce DC of up to about 0.6 for a sine and 0.7 for a square.
    // Locking their phases removes it.
    for (size_t shape = 0; shape < 2; shape++) {
        for (size_t i = 0; i < 2; i++) {
            float mean = meanOfPhaseLockedModulation(bank, sineTable,
                shapes[shape], indices[i]);
            TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, mean);
        }
    }

    sig_Buffer_destroy(&allocator, sineTable);
    sig_AdditiveWavetableBank_destroy(&allocator, bank);
}

void test_sig_dsp_WavetableBankReader(void) {
    size_t tableLength = 2048;
    struct sig_WavetableBank* bank = sig_WavetableBank_new(&allocator, 2,
        tableLength);
    sig_Buffer_fillWithWaveform(bank->waves[0], sig_waveform_sine,
        tableLength, 0.0f, 1.0f);
    sig_Buffer_fillWithWaveform(bank->waves[1], sig_waveform_triangle,
        tableLength, 0.0f, 1.0f);

    struct sig_dsp_Phasor* phasor = sig_dsp_Phasor_new(&allocator, context);
    phasor->inputs.frequency = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 440.0f);

    struct sig_dsp_WavetableBankReader* reader =
        sig_dsp_WavetableBankReader_new(&allocator, context);
    reader->wavetables = bank;
    reader->inputs.phase = phasor->outputs.main;
    reader->inputs.phaseOffset = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 0.25f);
    reader->inputs.tableIndex = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 0.25f);
    reader->inputs.mul = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 0.5f);
    reader->inputs.add = sig_AudioBlock_newWithValue(&allocator,
        audioSettings, 0.1f);

    // In a bank of two tables, an index of 0.25 is halfway between the first
    // and the second.
    for (size_t block = 0; block < 4; block++) {
        phasor->signal.generate(phasor);
        reader->signal.generate(reader);
        for (size_t i = 0; i < audioSettings->blockSize; i++) {
            float phase = FLOAT_ARRAY(phasor->outputs.main)[i] + 0.25f;
            phase -= floorf(phase);
            float radians = sig_TWOPI * phase;
            float mixed = 0.5f * sig_waveform_sine(radians) +
                0.5f * sig_waveform_triangle(radians);
            TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.5f * mixed + 0.1f,
                FLOAT_ARRAY(reader->outputs.main)[i]);
        }
    }

    sig_dsp_WavetableBankReader_destroy(&allocator, reader);
    sig_dsp_Phasor_destroy(&allocator, phasor);
    sig_WavetableBank_destroy(&allocator, bank);
}

#define CLOCK_PULSE_WIDTH 5

// Returns one sample of a clock that pulses at each sample in pulseStarts.
float clockPulse(size_t sample, const size_t* pulseStarts,
    size_t numPulses) {
    for (size_t i = 0; i < numPulses; i++) {
        if (sample >= pulseStarts[i] &&
            sample < pulseStarts[i] + CLOCK_PULSE_WIDTH) {
            return 1.0f;
        }
    }

    return 0.0f;
}

void test_sig_osc_ClockPhasor_followsPulses(void) {
    struct sig_osc_ClockPhasor phasor;
    sig_osc_ClockPhasor_init(&phasor);
    size_t period = 100;

    // The phasor starts at the second pulse, once it can measure the period.
    // From then on, it wraps at each pulse.
    for (size_t n = 0; n < period * 10; n++) {
        float pulse = n % period < CLOCK_PULSE_WIDTH ? 1.0f : 0.0f;
        float phase = sig_osc_ClockPhasor_generate(&phasor, pulse, 0.5f);
        float expected = n < period ? 0.0f :
            (float) ((n - period) % period) / (float) period;
        TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
            phaseDistance(expected, phase));
    }
}

void test_sig_osc_ClockPhasor_spreadsCorrection(void) {
    struct sig_osc_ClockPhasor phasor;
    sig_osc_ClockPhasor_init(&phasor);

    // The clock speeds up from a period of 100 samples to 80.
    size_t pulseStarts[9] = {0, 100, 200, 300, 400, 480, 560, 640, 720};
    float previousPhase = 0.0f;

    for (size_t n = 0; n < 800; n++) {
        float phase = sig_osc_ClockPhasor_generate(&phasor,
            clockPulse(n, pulseStarts, 9), 0.5f);

        if (n == 480) {
            // The pulse arrives 0.2 cycles early.
            TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
                phaseDistance(0.8f, phase));
        }

        // The phasor catches up gradually over the next period, advancing 1.2
        // cycles in 80 samples.
        TEST_ASSERT_TRUE(phaseDistance(previousPhase, phase) <=
            1.2f / 80.0f + 0.0001f);

        // It has caught up by the next pulse.
        if (n >= 560) {
            float expected = (float) ((n - 560) % 80) / 80.0f;
            TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
                phaseDistance(expected, phase));
        }

        previousPhase = phase;
    }
}

void test_sig_osc_ClockPhasor_slowsWithoutJumping(void) {
    struct sig_osc_ClockPhasor phasor;
    sig_osc_ClockPhasor_init(&phasor);

    // The clock slows down from a period of 100 samples to 120.
    size_t pulseStarts[8] = {0, 100, 200, 300, 400, 520, 640, 760};
    float previousPhase = 0.0f;

    for (size_t n = 0; n < 880; n++) {
        float phase = sig_osc_ClockPhasor_generate(&phasor,
            clockPulse(n, pulseStarts, 8), 0.5f);

        if (n == 520) {
            // The pulse arrives 0.2 cycles late.
            TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
                phaseDistance(0.2f, phase));
        }

        // The phasor slows down instead of moving backward, advancing 0.8
        // cycles in the next 120 samples.
        float step = phase - previousPhase;
        if (step < 0.0f) {
            step += 1.0f;
        }
        TEST_ASSERT_TRUE(step <= 0.01f + 0.0001f);

        if (n >= 640) {
            float expected = (float) ((n - 640) % 120) / 120.0f;
            TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
                phaseDistance(expected, phase));
        }

        previousPhase = phase;
    }
}

void test_sig_osc_ClockPhasor_keepsFrequencyWhenPulsesStop(void) {
    struct sig_osc_ClockPhasor phasor;
    sig_osc_ClockPhasor_init(&phasor);

    // The pulses stop after the sixth.
    size_t pulseStarts[6] = {0, 100, 200, 300, 400, 500};

    // The phasor continues at the clock's last frequency.
    for (size_t n = 0; n < 2000; n++) {
        float phase = sig_osc_ClockPhasor_generate(&phasor,
            clockPulse(n, pulseStarts, 6), 0.5f);
        if (n >= 100) {
            float expected = (float) ((n - 100) % 100) / 100.0f;
            TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f,
                phaseDistance(expected, phase));
        }
    }
}

void test_sig_osc_ClockPhasor_followsSlowClock(void) {
    struct sig_osc_ClockPhasor phasor;
    sig_osc_ClockPhasor_init(&phasor);

    // A 0.5 Hz clock at 48 kHz, for 20 seconds.
    size_t period = 96000;
    size_t numPulses = 10;

    for (size_t n = 0; n < period * numPulses; n++) {
        float pulse = n % period < CLOCK_PULSE_WIDTH ? 1.0f : 0.0f;
        float phase = sig_osc_ClockPhasor_generate(&phasor, pulse, 0.5f);

        // After the fourth pulse, the phasor wraps at each pulse.
        if (n % period == 0 && n / period >= 4) {
            TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f,
                phaseDistance(0.0f, phase));
        }
    }
}

void test_sig_osc_ClockPhasor_followsVerySlowClock(void) {
    struct sig_osc_ClockPhasor phasor;
    sig_osc_ClockPhasor_init(&phasor);

    // A 0.01 Hz clock at 48 kHz, for 600 seconds.
    size_t period = 4800000;
    size_t numPulses = 6;

    for (size_t n = 0; n < period * numPulses; n++) {
        float pulse = n % period < CLOCK_PULSE_WIDTH ? 1.0f : 0.0f;
        float phase = sig_osc_ClockPhasor_generate(&phasor, pulse, 0.5f);

        // After the fourth pulse, the phasor wraps at each pulse. Rounding adds
        // up to an error of about 0.0011 cycles over one period.
        if (n % period == 0 && n / period >= 4) {
            TEST_ASSERT_FLOAT_WITHIN(0.002f, 0.0f,
                phaseDistance(0.0f, phase));
        }
    }
}

void test_sig_dsp_ClockPhasor(void) {
    struct sig_dsp_ClockPhasor* phasor = sig_dsp_ClockPhasor_new(&allocator,
        context);
    float_array_ptr pulse = sig_AudioBlock_new(&allocator, audioSettings);
    phasor->inputs.pulse = pulse;
    size_t period = 100;
    size_t blockSize = audioSettings->blockSize;

    // The phasor follows the pulses across blocks, starting at the second one.
    for (size_t block = 0; block < 20; block++) {
        for (size_t i = 0; i < blockSize; i++) {
            size_t n = block * blockSize + i;
            FLOAT_ARRAY(pulse)[i] = n % period < CLOCK_PULSE_WIDTH ?
                1.0f : 0.0f;
        }

        phasor->signal.generate(phasor);

        for (size_t i = 0; i < blockSize; i++) {
            size_t n = block * blockSize + i;
            float expected = n < period ? 0.0f :
                (float) ((n - period) % period) / (float) period;
            TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, phaseDistance(expected,
                FLOAT_ARRAY(phasor->outputs.main)[i]));
        }
    }

    sig_dsp_ClockPhasor_destroy(&allocator, phasor);
}

void test_sig_dsp_Sequencer_stepsInOrder(void) {
    // With 1-sample steps, the output advances one value per sample,
    // cycling through all values when looping.
    struct sig_AudioSettings* localSettings = sig_AudioSettings_new(&allocator);
    localSettings->blockSize = 9;
    struct sig_SignalContext* localContext =
        sig_SignalContext_new(&allocator, localSettings);

    float oneSampleDur = 1.0f / localSettings->sampleRate;
    float durations[3] = {oneSampleDur, oneSampleDur, oneSampleDur};
    float values[3] = {1.0f, 2.0f, 3.0f};
    struct sig_Buffer durationsBuffer = {.length = 3, .samples = durations};
    struct sig_Buffer valuesBuffer = {.length = 3, .samples = values};

    struct sig_dsp_Sequencer* seq =
        sig_dsp_Sequencer_new(&allocator, localContext);
    seq->durations = &durationsBuffer;
    seq->values = &valuesBuffer;

    seq->signal.generate(seq);

    float expected[9] = {1, 2, 3, 1, 2, 3, 1, 2, 3};
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(expected,
        FLOAT_ARRAY(seq->outputs.main), 9);

    sig_dsp_Sequencer_destroy(&allocator, seq);
}

void test_sig_dsp_Sequencer_stepDuration(void) {
    // Each step's value should be held for the correct number of samples.
    struct sig_AudioSettings* localSettings = sig_AudioSettings_new(&allocator);
    localSettings->blockSize = 8;
    struct sig_SignalContext* localContext =
        sig_SignalContext_new(&allocator, localSettings);

    float twoSampleDur = 2.0f / localSettings->sampleRate;
    float durations[2] = {twoSampleDur, twoSampleDur};
    float values[2] = {1.0f, 2.0f};
    struct sig_Buffer durationsBuffer = {.length = 2, .samples = durations};
    struct sig_Buffer valuesBuffer = {.length = 2, .samples = values};

    struct sig_dsp_Sequencer* seq =
        sig_dsp_Sequencer_new(&allocator, localContext);
    seq->durations = &durationsBuffer;
    seq->values = &valuesBuffer;

    seq->signal.generate(seq);

    float expected[8] = {1, 1, 2, 2, 1, 1, 2, 2};
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(expected,
        FLOAT_ARRAY(seq->outputs.main), 8);

    sig_dsp_Sequencer_destroy(&allocator, seq);
}

void test_sig_dsp_Sequencer_looping(void) {
    // When the sequencer loops, the output cycles through values
    // in order indefinitely.
    struct sig_AudioSettings* localSettings = sig_AudioSettings_new(&allocator);
    localSettings->blockSize = 8;
    struct sig_SignalContext* localContext =
        sig_SignalContext_new(&allocator, localSettings);

    float oneSampleDur = 1.0f / localSettings->sampleRate;
    float durations[2] = {oneSampleDur, oneSampleDur};
    float values[2] = {3.0f, 7.0f};
    struct sig_Buffer durationsBuffer = {.length = 2, .samples = durations};
    struct sig_Buffer valuesBuffer = {.length = 2, .samples = values};

    struct sig_dsp_Sequencer* seq =
        sig_dsp_Sequencer_new(&allocator, localContext);
    seq->parameters.loop = 1.0f;
    seq->durations = &durationsBuffer;
    seq->values = &valuesBuffer;

    seq->signal.generate(seq);

    float expected[8] = {3, 7, 3, 7, 3, 7, 3, 7};
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(expected,
        FLOAT_ARRAY(seq->outputs.main), 8);

    sig_dsp_Sequencer_destroy(&allocator, seq);
}

void test_sig_dsp_Sequencer_noLoop(void) {
    // With loop disabled,
    // the output should go silent after the last step ends.
    struct sig_AudioSettings* localSettings = sig_AudioSettings_new(&allocator);
    localSettings->blockSize = 6;
    struct sig_SignalContext* localContext =
        sig_SignalContext_new(&allocator, localSettings);

    float oneSampleDur = 1.0f / localSettings->sampleRate;
    float durations[2] = {oneSampleDur, oneSampleDur};
    float values[2] = {1.0f, 2.0f};
    struct sig_Buffer durationsBuffer = {.length = 2, .samples = durations};
    struct sig_Buffer valuesBuffer = {.length = 2, .samples = values};

    struct sig_dsp_Sequencer* seq =
        sig_dsp_Sequencer_new(&allocator, localContext);
    seq->durations = &durationsBuffer;
    seq->values = &valuesBuffer;
    seq->parameters.loop = 0.0f;

    seq->signal.generate(seq);

    float expected[6] = {1, 2, 0, 0, 0, 0};
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(expected,
        FLOAT_ARRAY(seq->outputs.main), 6);

    sig_dsp_Sequencer_destroy(&allocator, seq);
}

void test_sig_dsp_Sequencer_holdLastValue(void) {
    // With holdLastValue enabled and loop disabled,
    // the last value should be held after the sequence ends,
    // rather than going silent.
    struct sig_AudioSettings* localSettings = sig_AudioSettings_new(&allocator);
    localSettings->blockSize = 6;
    struct sig_SignalContext* localContext =
        sig_SignalContext_new(&allocator, localSettings);

    float oneSampleDur = 1.0f / localSettings->sampleRate;
    float durations[2] = {oneSampleDur, oneSampleDur};
    float values[2] = {1.0f, 2.0f};
    struct sig_Buffer durationsBuffer = {.length = 2, .samples = durations};
    struct sig_Buffer valuesBuffer = {.length = 2, .samples = values};

    struct sig_dsp_Sequencer* seq =
        sig_dsp_Sequencer_new(&allocator, localContext);
    seq->durations = &durationsBuffer;
    seq->values = &valuesBuffer;
    seq->parameters.loop = 0.0f;
    seq->parameters.holdLastValue = 1.0f;

    seq->signal.generate(seq);

    float expected[6] = {1, 2, 2, 2, 2, 2};
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(expected,
        FLOAT_ARRAY(seq->outputs.main), 6);

    sig_dsp_Sequencer_destroy(&allocator, seq);
}

void test_sig_dsp_Sequencer_resetOnNext(void) {
    // With resetOnNext enabled,
    // the first sample of each step is zero.
    struct sig_AudioSettings* localSettings = sig_AudioSettings_new(&allocator);
    localSettings->blockSize = 8;
    struct sig_SignalContext* localContext =
        sig_SignalContext_new(&allocator, localSettings);

    float twoSampleDur = 2.0f / localSettings->sampleRate;
    float durations[2] = {twoSampleDur, twoSampleDur};
    float values[2] = {1.0f, 2.0f};
    struct sig_Buffer durationsBuffer = {.length = 2, .samples = durations};
    struct sig_Buffer valuesBuffer = {.length = 2, .samples = values};

    struct sig_dsp_Sequencer* seq =
        sig_dsp_Sequencer_new(&allocator, localContext);
    seq->durations = &durationsBuffer;
    seq->values = &valuesBuffer;
    seq->parameters.resetOnNext = 1.0f;

    seq->signal.generate(seq);

    float expected[8] = {0, 1, 0, 2, 0, 1, 0, 2};
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(expected,
        FLOAT_ARRAY(seq->outputs.main), 8);

    sig_dsp_Sequencer_destroy(&allocator, seq);
}

void test_sig_dsp_Sequencer_indexOutput(void) {
    // The index output should reflect the current step index,
    // cycling alongside the main output values.
    struct sig_AudioSettings* localSettings = sig_AudioSettings_new(&allocator);
    localSettings->blockSize = 9;
    struct sig_SignalContext* localContext =
        sig_SignalContext_new(&allocator, localSettings);

    float oneSampleDur = 1.0f / localSettings->sampleRate;
    float durations[3] = {oneSampleDur, oneSampleDur, oneSampleDur};
    float values[3] = {1.0f, 2.0f, 3.0f};
    struct sig_Buffer durationsBuffer = {.length = 3, .samples = durations};
    struct sig_Buffer valuesBuffer = {.length = 3, .samples = values};

    struct sig_dsp_Sequencer* seq =
        sig_dsp_Sequencer_new(&allocator, localContext);
    seq->durations = &durationsBuffer;
    seq->values = &valuesBuffer;

    seq->signal.generate(seq);

    float expectedMain[9]  = {1, 2, 3, 1, 2, 3, 1, 2, 3};
    float expectedIndex[9] = {0, 1, 2, 0, 1, 2, 0, 1, 2};
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(expectedMain,
        FLOAT_ARRAY(seq->outputs.main), 9);
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(expectedIndex,
        FLOAT_ARRAY(seq->outputs.index), 9);

    sig_dsp_Sequencer_destroy(&allocator, seq);
}

void test_sig_dsp_Sequencer_invalidSequence(void) {
    // Mismatched durations and values lengths should produce silence.
    struct sig_AudioSettings* localSettings = sig_AudioSettings_new(&allocator);
    localSettings->blockSize = 8;
    struct sig_SignalContext* localContext =
        sig_SignalContext_new(&allocator, localSettings);

    float oneSampleDur = 1.0f / localSettings->sampleRate;
    float durations[2] = {oneSampleDur, oneSampleDur};
    float values[3] = {1.0f, 2.0f, 3.0f};
    struct sig_Buffer durationsBuffer = {.length = 2, .samples = durations};
    struct sig_Buffer valuesBuffer = {.length = 3, .samples = values};

    struct sig_dsp_Sequencer* seq =
        sig_dsp_Sequencer_new(&allocator, localContext);
    seq->durations = &durationsBuffer;
    seq->values = &valuesBuffer;

    seq->signal.generate(seq);

    float expected[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    TEST_ASSERT_EQUAL_FLOAT_ARRAY(expected,
        FLOAT_ARRAY(seq->outputs.main), 8);

    sig_dsp_Sequencer_destroy(&allocator, seq);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_sig_fastMod1f);
    RUN_TEST(test_sig_fastMod1f_staysBelowOne);
    RUN_TEST(test_sig_flooredfmodf);
    RUN_TEST(test_sig_clamp);
    RUN_TEST(test_sig_linearMap_zeroSourceRange);
    RUN_TEST(test_sig_linearMap_identity);
    RUN_TEST(test_sig_linearMap_scaling);
    RUN_TEST(test_sig_linearMap_offset);
    RUN_TEST(test_sig_linearMap_inverted);
    RUN_TEST(test_sig_linearMap_negativeRange);
    RUN_TEST(test_sig_linearMap_bothNegative);
    RUN_TEST(test_sig_linearMap_clampedBelow);
    RUN_TEST(test_sig_linearMap_clampedAbove);
    RUN_TEST(test_sig_linearMap_zeroTargetRange);
    RUN_TEST(test_sig_unipolarToUint12);
    RUN_TEST(test_sig_bipolarToUint12);
    RUN_TEST(test_sig_bipolarToInvUint12);
    RUN_TEST(test_sig_randf);
    RUN_TEST(test_sig_randf_seed);
    RUN_TEST(test_sig_Random_withinRange);
    RUN_TEST(test_sig_Random_mean);
    RUN_TEST(test_sig_Random_reproducibility);
    RUN_TEST(test_sig_Random_independence);
    RUN_TEST(test_sig_midiToFreq);
    RUN_TEST(test_sig_freqToMidi);
    RUN_TEST(test_sig_sig_linearToFreq);
    RUN_TEST(test_sig_sig_freqToLinear);
    RUN_TEST(test_sig_fillWithValue);
    RUN_TEST(test_sig_fillWithSilence);
    RUN_TEST(test_sig_AudioSettings_new);
    RUN_TEST(test_sig_MALLOC_acceptsAddressOfAllocator);
    RUN_TEST(test_sig_samplesToSeconds);
    RUN_TEST(test_sig_AudioBlock_newWithValue);
    RUN_TEST(test_sig_interpolate_linear_wrapsAtEnd);
    RUN_TEST(test_sig_osc_Wavetable_negativePhaseStaysWithinTable);
    RUN_TEST(test_sig_osc_Oscillator_normalizedPhase);
    RUN_TEST(test_sig_osc_Oscillator_phaseIncrement);
    RUN_TEST(test_sig_FFT_forward);
    RUN_TEST(test_sig_FFT_forward_shortLengths);
    RUN_TEST(test_sig_FFT_inverse);
    RUN_TEST(test_sig_FFT_matchesDirectTransform);
    RUN_TEST(test_sig_FFT_rejectsInvalidLengths);
    RUN_TEST(test_sig_waveform_harmonicGain);
    RUN_TEST(test_sig_waveform_harmonicTaper);
    RUN_TEST(test_sig_STANDARD_WAVEFORMS);
    RUN_TEST(test_sig_waveform_sinePhaseTriangle);
    RUN_TEST(test_sig_waveform_sinePhaseSaw);
    RUN_TEST(test_sig_waveform_sinePhaseHarmonicGain);
    RUN_TEST(test_sig_SINE_PHASE_WAVEFORMS);
    RUN_TEST(test_sig_Buffer_fillWithHarmonics_matchesWaveforms);
    RUN_TEST(test_sig_Buffer_fillWithHarmonics_matchesSinePhaseWaveforms);
    RUN_TEST(test_sig_Buffer_fillWithHarmonics_limitsHarmonics);
    RUN_TEST(test_sig_Buffer_fillWithHarmonics_lanczosLimitsOvershoot);
    RUN_TEST(test_sig_Buffer_fillWithHarmonics_isBandlimited);
    RUN_TEST(test_sig_WavetableBank_readLinearAtPhase_wrapsTableIndex);
    RUN_TEST(test_sig_WavetableBank_init);
    RUN_TEST(test_sig_osc_WavetableBank_tableIndexIsCyclic);
    RUN_TEST(test_sig_osc_WavetableBank_tableIndex);
    RUN_TEST(test_sig_AdditiveWavetableBank_harmonicsStayBelowMax);
    RUN_TEST(test_sig_AdditiveWavetableBank_rejectsInvalidTableLength);
    RUN_TEST(test_sig_AdditiveWavetableBank_init);
    RUN_TEST(test_sig_AdditiveWavetableBank_customShapes);
    RUN_TEST(test_sig_AdditiveWavetableBank_tapersEachLevel);
    RUN_TEST(test_sig_AdditiveWavetableBank_levelForFrequency);
    RUN_TEST(test_sig_AdditiveWavetableBank_readLinearAtPhase);
    RUN_TEST(test_sig_osc_AdditiveWavetableBank_sine);
    RUN_TEST(test_sig_osc_AdditiveWavetableBank_aliasesLess);
    RUN_TEST(test_sig_osc_AdditiveWavetableBank_tableIndexIsCyclic);
    RUN_TEST(test_sig_dsp_AdditiveWavetableBankOscillator);
    RUN_TEST(test_sig_Buffer);
    RUN_TEST(test_sig_BufferView);
    RUN_TEST(test_sig_linearXFade);
    RUN_TEST(test_sig_DelayLine_linearComb_fractionalDelay);
    RUN_TEST(test_sig_DelayLine_linearComb_feedback);
    RUN_TEST(test_sig_dsp_Value);
    RUN_TEST(test_sig_dsp_ConstantValue);
    RUN_TEST(test_sig_dsp_TimedTriggerCounter);
    RUN_TEST(test_sig_dsp_Mul);
    RUN_TEST(test_sig_dsp_SineOscillator);
    RUN_TEST(test_sig_dsp_SineOscillator_accumulatesPhase);
    RUN_TEST(test_sig_dsp_SineOscillator_phaseWrapsAt2PI);
    RUN_TEST(test_test_sig_dsp_SineOscillator_isOffset);
    RUN_TEST(test_sig_dsp_Dust);
    RUN_TEST(test_sig_dsp_ClockDetector_square);
    RUN_TEST(test_sig_dsp_ClockDetector_sine);
    RUN_TEST(test_sig_dsp_ClockDetector_slowDown);
    RUN_TEST(test_sig_dsp_ClockDetector_stop);
    RUN_TEST(test_sig_dsp_TimedGate_unipolar);
    RUN_TEST(test_sig_dsp_TimedGate_resetOnTrigger);
    RUN_TEST(test_sig_dsp_TimedGate_bipolar);
    RUN_TEST(test_sig_dsp_List_wrapping);
    RUN_TEST(test_sig_dsp_List_noNormalization);
    RUN_TEST(test_sig_dsp_List_clamping);
    RUN_TEST(test_sig_dsp_List_interpolation);
    RUN_TEST(test_sig_dsp_List_noList);
    RUN_TEST(test_sig_dsp_DCBlock_AC);
    RUN_TEST(test_sig_dsp_DCBlock_DC);
    RUN_TEST(test_sig_softClip);
    RUN_TEST(test_sig_dsp_SoftClip);
    RUN_TEST(test_sig_filter_svf_shapes);
    RUN_TEST(test_sig_filter_SVF_generate);
    RUN_TEST(test_sig_filter_SVF_calculateCoefficients_atHalfSampleRate);
    RUN_TEST(test_sig_dsp_SVF_lowPass);
    RUN_TEST(test_sig_dsp_SVF_lowPass_blocksHighFrequency);
    RUN_TEST(test_sig_dsp_SVF_highPass);
    RUN_TEST(test_sig_dsp_SVF_highPass_passesHighFrequency);
    RUN_TEST(test_sig_dsp_SVF_bandPass);
    RUN_TEST(test_sig_dsp_SVF_notch);
    RUN_TEST(test_sig_dsp_SVF_allPass);
    RUN_TEST(test_sig_dsp_SVF_peak);
    RUN_TEST(test_sig_dsp_SVF_resonance);
    RUN_TEST(test_sig_dsp_SVF_highResonanceIsStable);
    RUN_TEST(test_sig_dsp_SVF_maxResonanceIsStable);
    RUN_TEST(test_sig_dsp_SVFLowPass);
    RUN_TEST(test_sig_filter_Ladder_generate);
    RUN_TEST(test_sig_filter_Ladder_calcStageInput);
    RUN_TEST(test_sig_filter_Ladder_calcStages);
    RUN_TEST(test_sig_dsp_Ladder_outputs);
    RUN_TEST(test_sig_osc_RatioPhasor_locksToWholeRatio);
    RUN_TEST(test_sig_osc_RatioPhasor_locksAcrossReferenceCycles);
    RUN_TEST(test_sig_osc_RatioPhasor_locksWhenTransposedByOctaves);
    RUN_TEST(test_sig_osc_RatioPhasor_locksToBackwardReference);
    RUN_TEST(test_sig_osc_RatioPhasor_followReference);
    RUN_TEST(test_sig_osc_RatioPhasor_glidesAfterRatioChange);
    RUN_TEST(test_sig_osc_RatioPhasor_followsWithoutLocking);
    RUN_TEST(test_sig_osc_RatioPhasor_followsFractionalTransposition);
    RUN_TEST(test_sig_osc_RatioPhasor_followsDenominatorBelowOne);
    RUN_TEST(test_sig_osc_RatioPhasor_realignsAfterDenominatorChange);
    RUN_TEST(test_sig_osc_RatioPhasor_followsRatioChangesWithinABlock);
    RUN_TEST(test_sig_osc_RatioPhasor_isAccurateWithoutLocking);
    RUN_TEST(test_sig_osc_RatioPhasor_limitsFrequency);
    RUN_TEST(test_sig_osc_RatioPhasor_limitsToNyquistByDefault);
    RUN_TEST(test_sig_osc_PeakFrequency_measuresPhaseRate);
    RUN_TEST(test_sig_osc_PeakFrequency_holdsAndReleasesPeak);
    RUN_TEST(test_sig_detent);
    RUN_TEST(test_sig_dsp_Detent);
    RUN_TEST(test_sig_dsp_Phasor);
    RUN_TEST(test_sig_dsp_Phasor_isAccurateAtLowFrequencies);
    RUN_TEST(test_sig_dsp_Phasor_runsBackward);
    RUN_TEST(test_sig_dsp_RatioPhasor);
    RUN_TEST(test_sig_dsp_RatioPhasor_transposesByOctaves);
    RUN_TEST(test_sig_dsp_RatioPhasor_limitsFrequency);
    RUN_TEST(test_sig_dsp_WavetableReader);
    RUN_TEST(test_sig_dsp_AdditiveWavetableBankReader);
    RUN_TEST(test_sig_dsp_AdditiveWavetableBankReader_holdsPeak);
    RUN_TEST(test_sig_dsp_RatioPhasor_phaseModulationHasNoDC);
    RUN_TEST(test_sig_dsp_WavetableBankReader);
    RUN_TEST(test_sig_osc_ClockPhasor_followsPulses);
    RUN_TEST(test_sig_osc_ClockPhasor_spreadsCorrection);
    RUN_TEST(test_sig_osc_ClockPhasor_slowsWithoutJumping);
    RUN_TEST(test_sig_osc_ClockPhasor_keepsFrequencyWhenPulsesStop);
    RUN_TEST(test_sig_osc_ClockPhasor_followsSlowClock);
    RUN_TEST(test_sig_osc_ClockPhasor_followsVerySlowClock);
    RUN_TEST(test_sig_dsp_ClockPhasor);
    RUN_TEST(test_sig_dsp_Sequencer_stepsInOrder);
    RUN_TEST(test_sig_dsp_Sequencer_stepDuration);
    RUN_TEST(test_sig_dsp_Sequencer_looping);
    RUN_TEST(test_sig_dsp_Sequencer_noLoop);
    RUN_TEST(test_sig_dsp_Sequencer_holdLastValue);
    RUN_TEST(test_sig_dsp_Sequencer_resetOnNext);
    RUN_TEST(test_sig_dsp_Sequencer_indexOutput);
    RUN_TEST(test_sig_dsp_Sequencer_invalidSequence);

    return UNITY_END();
}
