"""Compares the library's oversampling tables with independent scipy designs.

The FIR tables are compared with scipy.signal.remez at the same number of
taps, and the IIR tables with an elliptic half-band design from
scipy.signal.ellip at the same order. The script prints each stage's largest
difference and the stopband of the table as stored, and fails if a
difference exceeds TOLERANCE.

Usage: python compare-oversampling-tables.py path/to/oversampling-tables.inc
"""
import re
import sys

import numpy as np
from numpy.testing import assert_allclose
from scipy import optimize, signal

# The base sample rate and the passband edge for which the tables are
# compared. The tables are in normalised frequency, so the result does not
# depend on the base rate.
BASE_RATE = 48000.0
PASSBAND_EDGE = 20000.0

# The largest difference allowed between a stored value and scipy's value.
# The stored values are rounded to float, so they differ from scipy's by
# about 1e-7.
TOLERANCE = 1e-6

TABLE_PATTERN = re.compile(
    r"static const float sig_oversampling_(\w+?)_stage(\d+)\[\d+\] = "
    r"\{([^}]*)\};")


def read_tables(path):
    """Returns a dictionary from design name to its list of stage tables."""
    with open(path) as file:
        text = file.read()

    designs = {}
    for name, stage, values in TABLE_PATTERN.findall(text):
        table = [float(value.strip().rstrip("f"))
            for value in values.split(",") if value.strip()]
        designs.setdefault(name, {})[int(stage)] = np.array(table)

    return {name: [stages[k] for k in sorted(stages)]
        for name, stages in designs.items()}


def stage_edge(stage_index):
    """Returns the passband edge of a stage, normalised to its higher rate."""
    return PASSBAND_EDGE / (BASE_RATE * 2 ** (stage_index + 1))


def fir_stopband(table, stage_index):
    """Returns the largest stopband gain in dB of a stored FIR table.

    Value j of the table is twice the half-band filter's tap at an offset of
    2j + 1 from its centre tap, which is 0.5. The filter is symmetric, so
    each value contributes once for both of its taps.
    """
    edge = stage_edge(stage_index)
    frequencies = np.linspace(0.5 - edge, 0.5, 20001)
    offsets = 2 * np.arange(len(table)) + 1
    response = 0.5 + np.cos(
        2 * np.pi * np.outer(frequencies, offsets)) @ table

    return 20 * np.log10(np.max(np.abs(response)))


def scipy_fir_table(num_values, stage_index):
    """Returns scipy's equiripple design in the stored form.

    A half-band filter's nonzero taps away from the centre form a one-band
    filter of length 2M with a passband edge of twice the half-band's edge
    and a passband gain of 0.5. A one-band design with a gain of 1 therefore
    gives twice those taps, which is the stored form.
    """
    taps = signal.remez(2 * num_values, [0.0, 2.0 * stage_edge(stage_index)],
        [1.0], fs=1.0, maxiter=1000, grid_density=256)

    return taps[num_values:]


def ellip_edge_error(order, stopband, edge):
    """Returns the gain at the stopband edge of an elliptic half-band design,
    relative to its stopband attenuation."""
    ripple = -10 * np.log10(1 - 10 ** (-stopband / 10))
    zeros, poles, gain = signal.ellip(order, ripple, stopband, 2.0 * edge,
        output="zpk")
    _, response = signal.freqz_zpk(zeros, poles, gain,
        worN=[2 * np.pi * (0.5 - edge)])

    return 20 * np.log10(abs(response[0])) + stopband


def scipy_iir_table(num_values, stage_index):
    """Returns the allpass coefficients of scipy's elliptic half-band design.

    The design has order 2n + 1. Its attenuation is the one at which the
    stopband edge mirrors the passband edge, so it has a real pole at the
    origin and n conjugate pairs on the imaginary axis. Each coefficient is
    the squared radius of one pair.
    """
    order = 2 * num_values + 1
    edge = stage_edge(stage_index)
    candidates = np.arange(20.0, 160.0, 2.0)
    errors = []
    for stopband in candidates:
        try:
            errors.append(ellip_edge_error(order, stopband, edge))
        except (ValueError, ArithmeticError):
            errors.append(np.nan)

    bracket = None
    for low, high, low_error, high_error in zip(candidates[:-1],
            candidates[1:], errors[:-1], errors[1:]):
        if np.isfinite(low_error) and np.isfinite(high_error) and \
                low_error <= 0 < high_error:
            bracket = (low, high)
    if bracket is None:
        raise ValueError("scipy found no half-band design of order %d"
            % order)

    stopband = optimize.brentq(
        lambda value: ellip_edge_error(order, value, edge), *bracket,
        xtol=1e-12)
    ripple = -10 * np.log10(1 - 10 ** (-stopband / 10))
    _, poles, _ = signal.ellip(order, ripple, stopband, 2.0 * edge,
        output="zpk")

    return np.sort(np.abs(poles[poles.imag > 0]) ** 2)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)

    designs = read_tables(sys.argv[1])
    if not designs:
        sys.exit("No oversampling tables found in %s." % sys.argv[1])

    for name in sorted(designs):
        is_fir = name.startswith("fir")
        print(name)
        for stage_index, table in enumerate(designs[name]):
            if is_fir:
                reference = scipy_fir_table(len(table), stage_index)
            else:
                reference = scipy_iir_table(len(table), stage_index)
            difference = np.max(np.abs(table - reference))
            report = "  stage %d: %2d values, largest difference %.1e" % (
                stage_index, len(table), difference)
            if is_fir:
                report += ", stopband %.1f dB" % fir_stopband(table,
                    stage_index)
            print(report)
            assert_allclose(table, reference, rtol=0, atol=TOLERANCE,
                err_msg="%s stage %d differs from scipy's design" % (
                    name, stage_index))

    print("Every table matches scipy's design to within %.0e." % TOLERANCE)


if __name__ == "__main__":
    main()
