#include <complex.h>
#include <unity.h>
#include <libsignaletic.h>
#include <oversampling-design.h>

struct sig_design_RemezWorkspace workspace;

void setUp(void) {}

void tearDown(void) {}

void test_sig_design_solveLinearSystem(void) {
    // Rows contain the coefficients for an equation and its right side.
    double augmented[12] = {
        2.0, 1.0, -1.0, 8.0,
        -3.0, -1.0, 2.0, -11.0,
        -2.0, 1.0, 2.0, -3.0
    };
    double solution[3];
    struct sig_Status status;
    sig_Status_init(&status);

    sig_design_solveLinearSystem(augmented, 3, solution, &status);

    TEST_ASSERT_EQUAL(SIG_RESULT_SUCCESS, status.result);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 2.0, solution[0]);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 3.0, solution[1]);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, -1.0, solution[2]);
}

void test_sig_design_solveLinearSystem_singular(void) {
    double augmented[6] = {
        1.0, 2.0, 3.0,
        2.0, 4.0, 6.0
    };
    double solution[2];
    struct sig_Status status;
    sig_Status_init(&status);

    sig_design_solveLinearSystem(augmented, 2, solution, &status);

    TEST_ASSERT_EQUAL(SIG_ERROR_INVALID_ARGUMENT, status.result);
}

void test_sig_design_halfband_deviations_oneTapFIR(void) {
    // A table of {0.5} provides the response 0.5 + 0.5 * cos(w). The largest
    // deviation in each band is at the band edge, which is 75 degrees from
    // the band's end at stage 0 and 37.5 degrees at stage 1.
    float taps[1] = {0.5f};

    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 0.37059047744873963,
        sig_design_halfband_passbandDeviation(SIG_FILTER_HALFBAND_FIR,
            taps, 1, 0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 0.37059047744873963,
        sig_design_halfband_stopbandDeviation(SIG_FILTER_HALFBAND_FIR,
            taps, 1, 0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 0.1033233298543824,
        sig_design_halfband_passbandDeviation(SIG_FILTER_HALFBAND_FIR,
            taps, 1, 1));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 0.1033233298543824,
        sig_design_halfband_stopbandDeviation(SIG_FILTER_HALFBAND_FIR,
            taps, 1, 1));
}

void test_sig_design_halfband_designStage_firIsEquiripple(void) {
    float taps[sig_design_MAX_COEFFICIENTS];
    struct sig_Status status;
    sig_Status_init(&status);

    size_t numTaps = sig_design_halfband_designStage(&workspace,
        SIG_FILTER_HALFBAND_FIR, 0, 60.0, taps, sig_design_MAX_COEFFICIENTS,
        &status);

    TEST_ASSERT_EQUAL(SIG_RESULT_SUCCESS, status.result);
    double passband = sig_design_halfband_passbandDeviation(
        SIG_FILTER_HALFBAND_FIR, taps, numTaps, 0);
    double stopband = sig_design_halfband_stopbandDeviation(
        SIG_FILTER_HALFBAND_FIR, taps, numTaps, 0);
    TEST_ASSERT_DOUBLE_WITHIN(0.01 * stopband, stopband, passband);
}

void test_sig_design_halfband_designStage_exceedsCapacity(void) {
    // Stage 0 needs 11 values for 60 dB.
    float taps[10];
    struct sig_Status status;
    sig_Status_init(&status);

    size_t numTaps = sig_design_halfband_designStage(&workspace,
        SIG_FILTER_HALFBAND_FIR, 0, 60.0, taps, 10, &status);

    TEST_ASSERT_EQUAL(SIG_ERROR_EXCEEDS_CAPACITY, status.result);
    TEST_ASSERT_EQUAL_size_t(0, numTaps);
}

// Returns the magnitude of 0.5 * (A0(z^2) + z^-1 * A1(z^2)) at a frequency
// in radians per sample.
double iirTransferFunctionGain(const float* coefficients,
    size_t numCoefficients, double frequency) {
    double complex delay = cexp(-I * frequency);
    double complex branches[2] = {1.0, delay};

    for (size_t i = 0; i < numCoefficients; i++) {
        double a = coefficients[i];
        branches[i % 2] *= (a + delay * delay) / (1.0 + a * delay * delay);
    }

    return cabs(0.5 * (branches[0] + branches[1]));
}

void test_sig_design_halfband_deviations_iirMatchesTransferFunction(void) {
    float coefficients[4] = {
        0.0896980315f, 0.310919374f, 0.577350259f, 0.850669742f
    };
    double edge = sig_design_PI * sig_design_PASSBAND_EDGE;
    double expectedPassband = 0.0;
    double expectedStopband = 0.0;
    for (size_t i = 0; i <= sig_design_MEASUREMENT_GRID_SIZE; i++) {
        double frequency = edge * (double) i /
            (double) sig_design_MEASUREMENT_GRID_SIZE;
        expectedPassband = fmax(expectedPassband, fabs(1.0 -
            iirTransferFunctionGain(coefficients, 4, frequency)));
        expectedStopband = fmax(expectedStopband,
            iirTransferFunctionGain(coefficients, 4,
                sig_design_PI - frequency));
    }

    TEST_ASSERT_DOUBLE_WITHIN(1e-12, expectedPassband,
        sig_design_halfband_passbandDeviation(SIG_FILTER_HALFBAND_IIR,
            coefficients, 4, 0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, expectedStopband,
        sig_design_halfband_stopbandDeviation(SIG_FILTER_HALFBAND_IIR,
            coefficients, 4, 0));
}

void test_sig_design_halfband_designStage_iir(void) {
    float expected[6] = {
        0.0441819094f, 0.164188862f, 0.330744147f, 0.515086949f,
        0.702052832f, 0.894889653f
    };
    float coefficients[sig_design_MAX_COEFFICIENTS];
    struct sig_Status status;
    sig_Status_init(&status);

    size_t numCoefficients = sig_design_halfband_designStage(NULL,
        SIG_FILTER_HALFBAND_IIR, 0, 90.0, coefficients,
        sig_design_MAX_COEFFICIENTS, &status);

    TEST_ASSERT_EQUAL(SIG_RESULT_SUCCESS, status.result);
    TEST_ASSERT_EQUAL_size_t(6, numCoefficients);
    for (size_t i = 0; i < 6; i++) {
        TEST_ASSERT_FLOAT_WITHIN(1e-6f, expected[i], coefficients[i]);
    }
}

#define NUM_DESIGNS 4
#define MAX_DESIGN_VALUES 27

struct DesignCase {
    enum sig_filter_HalfbandType type;
    double attenuation;
    double ripple;
    size_t sizes[sig_OVERSAMPLING_MAX_STAGES];
    float reference[MAX_DESIGN_VALUES];
};

const struct DesignCase designCases[NUM_DESIGNS] = {
    {
        .type = SIG_FILTER_HALFBAND_FIR,
        .attenuation = 60.0,
        .ripple = 0.05,
        .sizes = {11, 3, 2, 2},
        .reference = {
            0.633364737f, -0.20260717f, 0.111861154f, -0.0703707337f,
            0.0460008793f, -0.0300496984f, 0.019153282f, -0.0116729727f,
            0.00664545456f, -0.00341133075f, 0.00168158964f,
            0.598113596f, -0.117934212f, 0.0203008074f,
            0.567485392f, -0.0677640885f,
            0.56375289f, -0.0637698248f
        }
    },
    {
        .type = SIG_FILTER_HALFBAND_FIR,
        .attenuation = 90.0,
        .ripple = 0.005,
        .sizes = {17, 5, 3, 2},
        .reference = {
            0.634402931f, -0.205638111f, 0.116643883f, -0.0765347257f,
            0.0530880913f, -0.0375648104f, 0.0266153198f, -0.0186615307f,
            0.0128358863f, -0.00859521888f, 0.0055604931f, -0.00344509212f,
            0.00202157511f, -0.00110602449f, 0.000550378172f,
            -0.000238033346f, 8.52031371e-05f,
            0.612602353f, -0.149287432f, 0.0463065505f, -0.0110487361f,
            0.00143231859f,
            0.589052081f, -0.102454245f, 0.0134085035f,
            0.56375289f, -0.0637698248f
        }
    },
    {
        .type = SIG_FILTER_HALFBAND_IIR,
        .attenuation = 60.0,
        .ripple = 0.001,
        .sizes = {4, 2, 2, 1},
        .reference = {
            0.0896980315f, 0.310919374f, 0.577350259f, 0.850669742f,
            0.126620442f, 0.56579572f,
            0.110301211f, 0.536772132f,
            0.335578203f
        }
    },
    {
        .type = SIG_FILTER_HALFBAND_IIR,
        .attenuation = 90.0,
        .ripple = 0.001,
        .sizes = {6, 3, 2, 2},
        .reference = {
            0.0441819094f, 0.164188862f, 0.330744147f, 0.515086949f,
            0.702052832f, 0.894889653f,
            0.0637878403f, 0.266780972f, 0.668548822f,
            0.110301211f, 0.536772132f,
            0.106725611f, 0.530058324f
        }
    }
};

float storage[sig_OVERSAMPLING_MAX_STAGES * sig_design_MAX_COEFFICIENTS];

void generateDesign(const struct DesignCase* designCase,
    struct sig_OversamplingDesign* design) {
    struct sig_Status status;
    sig_Status_init(&status);

    sig_design_oversamplingDesign(&workspace, designCase->type,
        designCase->attenuation, storage,
        sig_OVERSAMPLING_MAX_STAGES * sig_design_MAX_COEFFICIENTS, design,
        &status);

    TEST_ASSERT_EQUAL(SIG_RESULT_SUCCESS, status.result);
}

void test_sig_design_oversamplingDesign_matchesReferenceTables(void) {
    for (size_t i = 0; i < NUM_DESIGNS; i++) {
        const struct DesignCase* designCase = &designCases[i];
        const float* reference = designCase->reference;
        struct sig_OversamplingDesign design;
        generateDesign(designCase, &design);

        for (size_t k = 0; k < sig_OVERSAMPLING_MAX_STAGES; k++) {
            for (size_t j = 0; j < designCase->sizes[k]; j++) {
                TEST_ASSERT_FLOAT_WITHIN(1e-6f, reference[j],
                    design.stages[k].coefficients[j]);
            }
            reference += designCase->sizes[k];
        }
    }
}

void test_sig_design_oversamplingDesign_sizes(void) {
    for (size_t i = 0; i < NUM_DESIGNS; i++) {
        struct sig_OversamplingDesign design;
        generateDesign(&designCases[i], &design);

        for (size_t k = 0; k < sig_OVERSAMPLING_MAX_STAGES; k++) {
            TEST_ASSERT_EQUAL_size_t(designCases[i].sizes[k],
                design.stages[k].numCoefficients);
        }
    }
}

void test_sig_design_oversamplingDesign_stopbands(void) {
    for (size_t i = 0; i < NUM_DESIGNS; i++) {
        struct sig_OversamplingDesign design;
        generateDesign(&designCases[i], &design);

        for (size_t k = 0; k < sig_OVERSAMPLING_MAX_STAGES; k++) {
            double stopband = sig_design_halfband_stopbandDeviation(
                design.type, design.stages[k].coefficients,
                design.stages[k].numCoefficients, k);
            TEST_ASSERT_TRUE(20.0 * log10(stopband) <=
                -designCases[i].attenuation);
        }
    }
}

void test_sig_design_roundTripRipple_oneTapFIR(void) {
    // A table of {0.5} provides the response 0.5 + 0.5 * cos(w), which is
    // furthest from one at the passband edge. The edge is at 75 degrees in
    // stage 0 and at 37.5 degrees in stage 1. A round trip passes through
    // each stage twice.
    float taps[1] = {0.5f};
    struct sig_OversamplingDesign design = {
        .type = SIG_FILTER_HALFBAND_FIR,
        .stages = {{taps, 1}, {taps, 1}, {taps, 1}, {taps, 1}}
    };
    double stage0 = -40.0 * log10(0.5 + 0.5 * 0.25881904510252074);
    double stage1 = -40.0 * log10(0.5 + 0.5 * 0.7933533402912352);

    TEST_ASSERT_DOUBLE_WITHIN(1e-9, stage0,
        sig_design_roundTripRipple(&design, 1));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, stage0 + stage1,
        sig_design_roundTripRipple(&design, 2));
}

void test_sig_design_roundTripRipple_meetsTargets(void) {
    for (size_t i = 0; i < NUM_DESIGNS; i++) {
        struct sig_OversamplingDesign design;
        generateDesign(&designCases[i], &design);

        for (size_t k = 1; k <= sig_OVERSAMPLING_MAX_STAGES; k++) {
            TEST_ASSERT_TRUE(sig_design_roundTripRipple(&design, k) <=
                designCases[i].ripple);
        }
    }
}

void test_sig_oversampling_designsMatchGenerator(void) {
    const struct sig_OversamplingDesign* libraryDesigns[NUM_DESIGNS] = {
        &sig_oversampling_fir60,
        &sig_oversampling_fir90,
        &sig_oversampling_iir60,
        &sig_oversampling_iir90
    };

    for (size_t i = 0; i < NUM_DESIGNS; i++) {
        const struct sig_OversamplingDesign* expected = libraryDesigns[i];
        struct sig_OversamplingDesign design;
        generateDesign(&designCases[i], &design);

        TEST_ASSERT_EQUAL(design.type, expected->type);
        for (size_t k = 0; k < sig_OVERSAMPLING_MAX_STAGES; k++) {
            size_t numCoefficients = design.stages[k].numCoefficients;
            TEST_ASSERT_EQUAL_size_t(numCoefficients,
                expected->stages[k].numCoefficients);
            TEST_ASSERT_EQUAL_MEMORY(design.stages[k].coefficients,
                expected->stages[k].coefficients,
                numCoefficients * sizeof(float));
        }
    }
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_sig_design_solveLinearSystem);
    RUN_TEST(test_sig_design_solveLinearSystem_singular);
    RUN_TEST(test_sig_design_halfband_deviations_oneTapFIR);
    RUN_TEST(test_sig_design_halfband_designStage_firIsEquiripple);
    RUN_TEST(test_sig_design_halfband_designStage_exceedsCapacity);
    RUN_TEST(test_sig_design_halfband_deviations_iirMatchesTransferFunction);
    RUN_TEST(test_sig_design_halfband_designStage_iir);
    RUN_TEST(test_sig_design_oversamplingDesign_matchesReferenceTables);
    RUN_TEST(test_sig_design_oversamplingDesign_sizes);
    RUN_TEST(test_sig_design_oversamplingDesign_stopbands);
    RUN_TEST(test_sig_design_roundTripRipple_oneTapFIR);
    RUN_TEST(test_sig_design_roundTripRipple_meetsTargets);
    RUN_TEST(test_sig_oversampling_designsMatchGenerator);

    return UNITY_END();
}
