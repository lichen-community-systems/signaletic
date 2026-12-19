#include <oversampling-design.h>

static size_t sig_design_findPivotRow(const double* augmented, size_t size,
    size_t column) {
    const size_t numColumns = size + 1;
    size_t pivot = column;

    for (size_t row = column + 1; row < size; row++) {
        if (fabs(augmented[row * numColumns + column]) >
            fabs(augmented[pivot * numColumns + column])) {
            pivot = row;
        }
    }

    return pivot;
}

static void sig_design_swapRows(double* augmented, size_t numColumns,
    size_t first, size_t second) {
    for (size_t column = 0; column < numColumns; column++) {
        double value = augmented[first * numColumns + column];
        augmented[first * numColumns + column] =
            augmented[second * numColumns + column];
        augmented[second * numColumns + column] = value;
    }
}

static void sig_design_eliminateColumn(double* augmented, size_t size,
    size_t column) {
    const size_t numColumns = size + 1;
    const double* pivotRow = &augmented[column * numColumns];

    for (size_t row = column + 1; row < size; row++) {
        double* target = &augmented[row * numColumns];
        const double scale = target[column] / pivotRow[column];

        for (size_t i = column; i < numColumns; i++) {
            target[i] -= scale * pivotRow[i];
        }
    }
}

static void sig_design_backSubstitute(const double* augmented, size_t size,
    double* solution) {
    const size_t numColumns = size + 1;

    for (size_t i = size; i > 0; i--) {
        const size_t row = i - 1;
        const double* source = &augmented[row * numColumns];
        double sum = source[size];

        for (size_t column = row + 1; column < size; column++) {
            sum -= source[column] * solution[column];
        }

        solution[row] = sum / source[row];
    }
}

void sig_design_solveLinearSystem(double* SIG_RESTRICT augmented, size_t size,
    double* SIG_RESTRICT solution, struct sig_Status* status) {
    const size_t numColumns = size + 1;

    for (size_t column = 0; column < size; column++) {
        size_t pivot = sig_design_findPivotRow(augmented, size, column);
        if (augmented[pivot * numColumns + column] == 0.0) {
            sig_Status_reportResult(status, SIG_ERROR_INVALID_ARGUMENT);
            return;
        }

        sig_design_swapRows(augmented, numColumns, column, pivot);
        sig_design_eliminateColumn(augmented, size, column);
    }

    sig_design_backSubstitute(augmented, size, solution);
    sig_Status_reportResult(status, SIG_RESULT_SUCCESS);
}

// Returns a stage's passband edge in radians per sample at the stage's higher
// sample rate.
static double sig_design_passbandEdge(size_t stageIndex) {
    return 2.0 * sig_design_PI * sig_design_PASSBAND_EDGE /
        (double) ((size_t) 2 << stageIndex);
}

// Returns the zero-phase response of a half-band FIR filter at a frequency in
// radians per sample. taps[k] is twice the filter's tap at an offset of
// 2k + 1 from its centre tap, and the centre tap is 0.5.
static double sig_design_halfbandFIR_response(const float* taps,
    size_t numTaps, double frequency) {
    double sum = 0.5;

    for (size_t k = 0; k < numTaps; k++) {
        sum += (double) taps[k] * cos((double) (2 * k + 1) * frequency);
    }

    return sum;
}

// Returns the phase of the allpass section (a + z^-2) / (1 + a * z^-2) at a
// frequency in radians per sample.
static double sig_design_allpassPhase(double a, double frequency) {
    return -2.0 * frequency + 2.0 * atan2(a * sin(2.0 * frequency),
        1.0 + a * cos(2.0 * frequency));
}

// Returns the gain of a two-path allpass half-band filter at a frequency in
// radians per sample, which is the cosine of half the phase difference
// between its branches. The sections with even-indexed coefficients form one
// branch. The sections with odd-indexed coefficients form the other, which
// also has a one-sample delay.
static double sig_design_halfbandIIR_response(const float* coefficients,
    size_t numCoefficients, double frequency) {
    double difference = frequency;

    for (size_t i = 0; i < numCoefficients; i++) {
        double phase = sig_design_allpassPhase((double) coefficients[i],
            frequency);
        difference += i % 2 == 0 ? phase : -phase;
    }

    return cos(0.5 * difference);
}

static double sig_design_halfband_response(enum sig_filter_HalfbandType type,
    const float* coefficients, size_t numCoefficients, double frequency) {
    if (type == SIG_FILTER_HALFBAND_IIR) {
        return sig_design_halfbandIIR_response(coefficients, numCoefficients,
            frequency);
    }

    return sig_design_halfbandFIR_response(coefficients, numCoefficients,
        frequency);
}

double sig_design_halfband_passbandDeviation(
    enum sig_filter_HalfbandType type, const float* coefficients,
    size_t numCoefficients, size_t stageIndex) {
    const double edge = sig_design_passbandEdge(stageIndex);
    double deviation = 0.0;

    for (size_t i = 0; i <= sig_design_MEASUREMENT_GRID_SIZE; i++) {
        double frequency = edge * (double) i /
            (double) sig_design_MEASUREMENT_GRID_SIZE;
        double gain = fabs(sig_design_halfband_response(type, coefficients,
            numCoefficients, frequency));
        deviation = fmax(deviation, fabs(gain - 1.0));
    }

    return deviation;
}

double sig_design_halfband_stopbandDeviation(
    enum sig_filter_HalfbandType type, const float* coefficients,
    size_t numCoefficients, size_t stageIndex) {
    const double edge = sig_design_passbandEdge(stageIndex);
    double deviation = 0.0;

    for (size_t i = 0; i <= sig_design_MEASUREMENT_GRID_SIZE; i++) {
        double frequency = sig_design_PI - edge * (double) i /
            (double) sig_design_MEASUREMENT_GRID_SIZE;
        double gain = fabs(sig_design_halfband_response(type, coefficients,
            numCoefficients, frequency));
        deviation = fmax(deviation, gain);
    }

    return deviation;
}

static double sig_design_decibels(double gain) {
    return 20.0 * log10(gain);
}

static double sig_design_sign(double value) {
    return (double) (value > 0.0) - (double) (value < 0.0);
}

// Returns the amplitude of a symmetric filter with an even number of taps,
// which is the sum of coefficients[k] * cos((k + 1/2) * frequency).
static double sig_design_remez_amplitude(const double* coefficients,
    size_t numCoefficients, double frequency) {
    double sum = 0.0;

    for (size_t k = 0; k < numCoefficients; k++) {
        sum += coefficients[k] * cos(((double) k + 0.5) * frequency);
    }

    return sum;
}

// Writes one equation for each extremal point.
// The amplitude at the point, plus or minus the deviation, equals one.
static void sig_design_remez_fillSystem(
    struct sig_design_RemezWorkspace* workspace, size_t numCoefficients,
    double edge) {
    const size_t count = numCoefficients + 1;
    const size_t numColumns = count + 1;

    for (size_t i = 0; i < count; i++) {
        double* row = &workspace->matrix[i * numColumns];
        double frequency = edge * (double) workspace->points[i] /
            (double) sig_design_REMEZ_GRID_SIZE;

        for (size_t k = 0; k < numCoefficients; k++) {
            row[k] = cos(((double) k + 0.5) * frequency);
        }

        row[numCoefficients] = i % 2 == 0 ? 1.0 : -1.0;
        row[count] = 1.0;
    }
}

// Writes the error of the current solution at every grid point and
// returns the largest magnitude.
static double sig_design_remez_measureError(
    struct sig_design_RemezWorkspace* workspace, size_t numCoefficients,
    double edge) {
    double worst = 0.0;

    for (size_t i = 0; i <= sig_design_REMEZ_GRID_SIZE; i++) {
        double frequency = edge * (double) i /
            (double) sig_design_REMEZ_GRID_SIZE;
        workspace->error[i] = 1.0 - sig_design_remez_amplitude(
            workspace->solution, numCoefficients, frequency);
        worst = fmax(worst, fabs(workspace->error[i]));
    }

    return worst;
}

// Writes the grid indices of the error's local extrema, keeping the largest
// of each run of extrema that have the same sign. Returns their number.
static size_t sig_design_remez_findExtrema(const double* error, size_t length,
    size_t* extrema) {
    const size_t last = length - 1;
    size_t numExtrema = 0;

    for (size_t i = 0; i <= last; i++) {
        const double sign = sig_design_sign(error[i]);
        const double size = sign * error[i];
        bool risesFromLeft = i == 0 || size >= sign * error[i - 1];
        bool fallsToRight = i == last || size > sign * error[i + 1];
        if (!risesFromLeft || !fallsToRight) {
            continue;
        }

        if (numExtrema > 0 &&
            sig_design_sign(error[extrema[numExtrema - 1]]) == sign) {
            if (size > fabs(error[extrema[numExtrema - 1]])) {
                extrema[numExtrema - 1] = i;
            }
        } else {
            extrema[numExtrema] = i;
            numExtrema++;
        }
    }

    return numExtrema;
}

// Replaces the extremal points with the error's alternating extrema.
// When the error has more extrema than points, the function discards
// the smaller of the first and the last until the numbers match.
// Returns false if the error has too few extrema.
static bool sig_design_remez_exchangePoints(
    struct sig_design_RemezWorkspace* workspace, size_t count) {
    const double* error = workspace->error;
    const size_t* extrema = workspace->extrema;
    size_t numExtrema = sig_design_remez_findExtrema(error,
        sig_design_REMEZ_GRID_SIZE + 1, workspace->extrema);
    size_t first = 0;

    while (numExtrema > count) {
        double firstSize = fabs(error[extrema[first]]);
        double lastSize = fabs(error[extrema[first + numExtrema - 1]]);
        if (firstSize < lastSize) {
            first++;
        }
        numExtrema--;
    }

    if (numExtrema < count) {
        return false;
    }

    for (size_t i = 0; i < count; i++) {
        workspace->points[i] = extrema[first + i];
    }

    return true;
}

// Finds the coefficients that minimise the largest difference between one
// and the amplitude of sig_design_remez_amplitude, from zero to an edge
// frequency in radians per sample. The coefficients are the first
// numCoefficients values of the workspace's solution.
static void sig_design_remezOneBand(
    struct sig_design_RemezWorkspace* workspace, size_t numCoefficients,
    double edge, struct sig_Status* status) {
    const size_t count = numCoefficients + 1;
    struct sig_Status solveStatus;

    for (size_t i = 0; i < count; i++) {
        workspace->points[i] = (size_t) floor(
            (double) (sig_design_REMEZ_GRID_SIZE * i) /
            (double) numCoefficients + 0.5);
    }

    for (size_t i = 0; i < sig_design_REMEZ_MAX_ITERATIONS; i++) {
        sig_design_remez_fillSystem(workspace, numCoefficients, edge);
        sig_Status_init(&solveStatus);
        sig_design_solveLinearSystem(workspace->matrix, count,
            workspace->solution, &solveStatus);
        if (solveStatus.result != SIG_RESULT_SUCCESS) {
            break;
        }

        double deviation = fabs(workspace->solution[numCoefficients]);
        double worst = sig_design_remez_measureError(workspace,
            numCoefficients, edge);
        if (worst - deviation <= 1e-9 * deviation) {
            sig_Status_reportResult(status, SIG_RESULT_SUCCESS);
            return;
        }

        if (!sig_design_remez_exchangePoints(workspace, count)) {
            break;
        }
    }

    sig_Status_reportResult(status, SIG_ERROR_INVALID_ARGUMENT);
}

static size_t sig_design_halfbandFIR_designStage(
    struct sig_design_RemezWorkspace* workspace, size_t stageIndex,
    double attenuation, float* taps, size_t capacity,
    struct sig_Status* status) {
    const double edge = 2.0 * sig_design_passbandEdge(stageIndex);
    struct sig_Status remezStatus;

    for (size_t numTaps = 2; numTaps <= capacity &&
        numTaps <= sig_design_MAX_COEFFICIENTS; numTaps++) {
        sig_Status_init(&remezStatus);
        sig_design_remezOneBand(workspace, numTaps, edge, &remezStatus);
        if (remezStatus.result != SIG_RESULT_SUCCESS) {
            sig_Status_reportResult(status, remezStatus.result);
            return 0;
        }

        // The exchange's coefficients are four times the half-band taps.
        for (size_t k = 0; k < numTaps; k++) {
            taps[k] = (float) (0.5 * workspace->solution[k]);
        }

        double stopband = sig_design_halfband_stopbandDeviation(
            SIG_FILTER_HALFBAND_FIR, taps, numTaps, stageIndex);
        if (sig_design_decibels(stopband) <= -attenuation) {
            sig_Status_reportResult(status, SIG_RESULT_SUCCESS);
            return numTaps;
        }
    }

    sig_Status_reportResult(status, SIG_ERROR_EXCEEDS_CAPACITY);
    return 0;
}

// Returns one allpass coefficient of an elliptic half-band filter.
// k is the filter's selectivity, q is its nome, and index counts from 1 to
// the number of coefficients. The two sums are truncated theta-function
// series. For every transition width, their terms fall below the precision of
// a double long before the last one.
static double sig_design_ellipticCoefficient(double k, double q, size_t order,
    size_t index) {
    const size_t numTerms = 50;
    const double angle = (double) index * sig_design_PI / (double) order;
    double numerator = 0.0;
    double denominator = 0.5;

    for (size_t i = 0; i < numTerms; i++) {
        const double sign = i % 2 == 0 ? 1.0 : -1.0;
        numerator += sign * pow(q, (double) (i * (i + 1))) *
            sin((double) (2 * i + 1) * angle);
        denominator -= sign * pow(q, (double) ((i + 1) * (i + 1))) *
            cos((double) (2 * (i + 1)) * angle);
    }

    const double ratio = numerator * pow(q, 0.25) / denominator;
    const double ratioSquared = ratio * ratio;
    const double x = sqrt((1.0 - ratioSquared * k) *
        (1.0 - ratioSquared / k)) / (1.0 + ratioSquared);

    return (1.0 - x) / (1.0 + x);
}

// Writes the allpass coefficients of an elliptic half-band filter.
// transition is the width of the transition band as a fraction of the
// filter's sample rate. The closed form yields the coefficients in ascending
// order.
//
// This closed form is by Valenzuela and Constantinides ("Digital signal
// processing schemes for efficient interpolation and decimation", IEE
// Proceedings G, 1983). The code is a port of the PolyphaseIir2Designer
// class in HIIR 1.50 by Laurent de Soras, which is released under the WTFPL
// version 2.
static void sig_design_ellipticHalfband(size_t numCoefficients,
    double transition, double* coefficients) {
    const double tangent = tan((1.0 - 2.0 * transition) * sig_design_PI / 4.0);
    const double k = tangent * tangent;
    const double root = pow(1.0 - k * k, 0.25);
    const double e = 0.5 * (1.0 - root) / (1.0 + root);
    const double e4 = e * e * e * e;
    const double q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));
    const size_t order = 2 * numCoefficients + 1;

    for (size_t i = 0; i < numCoefficients; i++) {
        coefficients[i] = sig_design_ellipticCoefficient(k, q, order, i + 1);
    }
}

static size_t sig_design_halfbandIIR_designStage(size_t stageIndex,
    double attenuation, float* coefficients, size_t capacity,
    struct sig_Status* status) {
    const double transition = 0.5 -
        sig_design_passbandEdge(stageIndex) / sig_design_PI;
    double exact[sig_design_MAX_COEFFICIENTS];

    for (size_t numCoefficients = 1; numCoefficients <= capacity &&
        numCoefficients <= sig_design_MAX_COEFFICIENTS; numCoefficients++) {
        sig_design_ellipticHalfband(numCoefficients, transition, exact);
        for (size_t i = 0; i < numCoefficients; i++) {
            coefficients[i] = (float) exact[i];
        }

        double stopband = sig_design_halfband_stopbandDeviation(
            SIG_FILTER_HALFBAND_IIR, coefficients, numCoefficients,
            stageIndex);
        if (sig_design_decibels(stopband) <= -attenuation) {
            sig_Status_reportResult(status, SIG_RESULT_SUCCESS);
            return numCoefficients;
        }
    }

    sig_Status_reportResult(status, SIG_ERROR_EXCEEDS_CAPACITY);
    return 0;
}

size_t sig_design_halfband_designStage(
    struct sig_design_RemezWorkspace* workspace,
    enum sig_filter_HalfbandType type, size_t stageIndex, double attenuation,
    float* coefficients, size_t capacity, struct sig_Status* status) {
    if (type == SIG_FILTER_HALFBAND_IIR) {
        return sig_design_halfbandIIR_designStage(stageIndex, attenuation,
            coefficients, capacity, status);
    }

    return sig_design_halfbandFIR_designStage(workspace, stageIndex,
        attenuation, coefficients, capacity, status);
}

void sig_design_oversamplingDesign(
    struct sig_design_RemezWorkspace* workspace,
    enum sig_filter_HalfbandType type, double attenuation, float* storage,
    size_t capacity, struct sig_OversamplingDesign* design,
    struct sig_Status* status) {
    struct sig_Status stageStatus;
    size_t numStored = 0;
    design->type = type;

    for (size_t i = 0; i < sig_OVERSAMPLING_MAX_STAGES; i++) {
        sig_Status_init(&stageStatus);
        size_t numCoefficients = sig_design_halfband_designStage(workspace,
            type, i, attenuation, &storage[numStored], capacity - numStored,
            &stageStatus);
        if (stageStatus.result != SIG_RESULT_SUCCESS) {
            sig_Status_reportResult(status, stageStatus.result);
            return;
        }

        design->stages[i].coefficients = &storage[numStored];
        design->stages[i].numCoefficients = numCoefficients;
        numStored += numCoefficients;
    }

    sig_Status_reportResult(status, SIG_RESULT_SUCCESS);
}

// Returns the gain in decibels of a round trip through a design's first
// stages, at a frequency in radians per sample at the base rate.
static double sig_design_roundTripGain(
    const struct sig_OversamplingDesign* design, size_t numStages,
    double frequency) {
    double gain = 0.0;

    for (size_t i = 0; i < numStages; i++) {
        const struct sig_filter_HalfbandStage* stage = &design->stages[i];
        double stageFrequency = frequency / (double) ((size_t) 2 << i);
        double response = sig_design_halfband_response(design->type,
            stage->coefficients, stage->numCoefficients, stageFrequency);
        gain += 2.0 * sig_design_decibels(fabs(response));
    }

    return gain;
}

double sig_design_roundTripRipple(const struct sig_OversamplingDesign* design,
    size_t numStages) {
    const double edge = 2.0 * sig_design_PI * sig_design_PASSBAND_EDGE;
    double ripple = 0.0;

    for (size_t i = 0; i <= sig_design_MEASUREMENT_GRID_SIZE; i++) {
        double frequency = edge * (double) i /
            (double) sig_design_MEASUREMENT_GRID_SIZE;
        ripple = fmax(ripple, fabs(sig_design_roundTripGain(design,
            numStages, frequency)));
    }

    return ripple;
}
