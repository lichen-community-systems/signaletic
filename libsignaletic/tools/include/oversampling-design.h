#ifndef OVERSAMPLING_DESIGN_H
#define OVERSAMPLING_DESIGN_H

#include <libsignaletic.h>

#ifdef __cplusplus
extern "C" {
#endif

#define sig_design_PI 3.14159265358979323846

/**
 * The passband edge for all oversampling designs, as a fraction of the base
 * sample rate. 20 kHz at a base rate of 48 kHz.
 */
#define sig_design_PASSBAND_EDGE (20000.0 / 48000.0)

/**
 * The number of intervals in the frequency grid on which the design functions
 * measure a band of a filter's response.
 */
#define sig_design_MEASUREMENT_GRID_SIZE 20000

/**
 * The maximum number of coefficients for a stage.
 */
#define sig_design_MAX_COEFFICIENTS 63

/**
 * The number of intervals in the Remez exchange frequency grid.
 */
#define sig_design_REMEZ_GRID_SIZE 16384

/**
 * The number of iterations before stopping the Remez exchange and
 * reporting a failure to converge.
 */
#define sig_design_REMEZ_MAX_ITERATIONS 100

/**
 * @brief The working memory of the Remez exchange.
 *
 * A caller can pass one workspace to every design function call, without
 * initialising or clearing it.
 */
struct sig_design_RemezWorkspace {
    /**
     * @brief The augmented matrix of the exchange's linear system.
     */
    double matrix[(sig_design_MAX_COEFFICIENTS + 1) *
        (sig_design_MAX_COEFFICIENTS + 2)];

    /**
     * @brief The filter coefficients, followed by the deviation at the
     * extremal points.
     */
    double solution[sig_design_MAX_COEFFICIENTS + 1];

    /**
     * @brief The approximation error at each grid point.
     */
    double error[sig_design_REMEZ_GRID_SIZE + 1];

    /**
     * @brief The grid indices of the error's alternating extrema.
     */
    size_t extrema[sig_design_REMEZ_GRID_SIZE + 1];

    /**
     * @brief The grid indices of the current extremal points.
     */
    size_t points[sig_design_MAX_COEFFICIENTS + 1];
};

/**
 * @brief Solves a system of linear equations by Gaussian elimination with
 * partial pivoting.
 *
 * @param augmented the system's augmented matrix, as size rows of size + 1
 * values, which the function overwrites
 * @param size the number of equations and unknowns
 * @param solution an array that receives the size unknowns
 * @param status the result. SIG_ERROR_INVALID_ARGUMENT if the system has no
 * single solution.
 */
void sig_design_solveLinearSystem(double* SIG_RESTRICT augmented, size_t size,
    double* SIG_RESTRICT solution, struct sig_Status* status);

/**
 * @brief Measures the largest deviation from unity gain in the passband of an
 * oversampling stage's half-band filter.
 *
 * The passband extends from zero to sig_design_PASSBAND_EDGE.
 *
 * @param type the kind of half-band filter
 * @param coefficients the stage's table
 * @param numCoefficients the number of values in the table
 * @param stageIndex the stage's position in its design, where stage 0
 * converts between the base rate and twice the base rate
 * @return double the largest deviation, as a linear gain
 */
double sig_design_halfband_passbandDeviation(
    enum sig_filter_HalfbandType type, const float* coefficients,
    size_t numCoefficients, size_t stageIndex);

/**
 * @brief Measures the largest gain in the stopband of an oversampling stage's
 * half-band filter.
 *
 * The stopband is the mirror image of the passband about a quarter of the
 * stage's higher sample rate.
 *
 * @param type the kind of half-band filter
 * @param coefficients the stage's table
 * @param numCoefficients the number of values in the table
 * @param stageIndex the stage's position in its design, where stage 0
 * converts between the base rate and twice the base rate
 * @return double the largest linear gain
 */
double sig_design_halfband_stopbandDeviation(
    enum sig_filter_HalfbandType type, const float* coefficients,
    size_t numCoefficients, size_t stageIndex);

/**
 * @brief Designs the table of one stage of an oversampling design.
 *
 * The function finds the smallest table that meets the attenuation after its
 * values are rounded to float.
 *
 * An FIR table is an equiripple design, in the form used by
 * sig_filter_halfbandFIR_interpolate. Value k is twice the tap 2k + 1
 * places from the centre tap.
 *
 * An IIR table is an elliptic design consisting of the coefficients of its
 * first-order allpass sections in ascending order.
 *
 * @param workspace the working memory for an FIR design, or NULL for an IIR
 * design
 * @param type the kind of half-band filter
 * @param stageIndex the stage's position in its design, where stage 0
 * converts between the base rate and twice the base rate
 * @param attenuation the least stopband attenuation, in decibels
 * @param coefficients an array that receives the table
 * @param capacity the number of values that the array has room for
 * @param status the result. SIG_ERROR_EXCEEDS_CAPACITY if the table needs
 * more values than capacity or sig_design_MAX_COEFFICIENTS.
 * SIG_ERROR_INVALID_ARGUMENT if the Remez exchange fails.
 * @return size_t the number of values in the table, or 0 if the design fails
 */
size_t sig_design_halfband_designStage(
    struct sig_design_RemezWorkspace* workspace,
    enum sig_filter_HalfbandType type, size_t stageIndex, double attenuation,
    float* coefficients, size_t capacity, struct sig_Status* status);

/**
 * @brief Fills an oversampling design with a table for each stage.
 *
 * Writes the stages' tables consecutively into storage and points each
 * stage at its table. The design is valid only as long as storage is.
 *
 * @param workspace the working memory for an FIR design, or NULL for an IIR
 * design
 * @param type the kind of half-band filter
 * @param attenuation the least stopband attenuation of each stage, in
 * decibels
 * @param storage an array that receives the tables
 * @param capacity the number of values that storage has room for
 * @param design the design to fill
 * @param status the result. If a stage fails, the error from
 * sig_design_halfband_designStage.
 */
void sig_design_oversamplingDesign(
    struct sig_design_RemezWorkspace* workspace,
    enum sig_filter_HalfbandType type, double attenuation, float* storage,
    size_t capacity, struct sig_OversamplingDesign* design,
    struct sig_Status* status);

/**
 * @brief Measures the passband ripple of a round trip through an
 * oversampling design.
 *
 * A round trip upsamples through the design's first numStages stages and
 * downsamples back through them. The function multiplies the stages' gains,
 * ignoring the images and aliases that the stages don't fully reject.
 *
 * @param design the design to measure
 * @param numStages the number of stages in each direction
 * @return double the largest deviation of the round trip's gain from 0 dB
 * in the passband, in decibels
 */
double sig_design_roundTripRipple(const struct sig_OversamplingDesign* design,
    size_t numStages);

#ifdef __cplusplus
}
#endif

#endif // OVERSAMPLING_DESIGN_H
