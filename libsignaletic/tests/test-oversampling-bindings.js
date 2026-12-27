// Tests the oversampling entries of the WebAssembly bindings.
"use strict";

const assert = require("node:assert/strict");
const path = require("node:path");
const {before, test} = require("node:test");

const HEAP_SIZE = 4 * 1024 * 1024;

let Module;
let sig;
let allocator;

before(async () => {
    Module = require(path.join(__dirname, "..", "build", "wasm",
        "libsignaletic.js"));
    await new Promise((resolve) => {
        Module.onRuntimeInitialized = resolve;
    });
    sig = new Module.Signaletic();
    allocator = sig.TLSFAllocator_new(HEAP_SIZE);
});

// Returns a view of the samples at a pointer into the module's memory.
function samplesAt(pointer, length) {
    return new Float32Array(Module.HEAPF32.buffer, pointer, length);
}

// Allocates a sample array that contains the given values, and returns a
// pointer to it.
function newSamples(values) {
    const pointer = sig.samples_new(allocator, values.length);
    samplesAt(pointer, values.length).set(values);

    return pointer;
}

function newSilence(length) {
    return newSamples(new Float32Array(length));
}

// Copies the samples at a pointer into an array. Adding zero turns a
// negative zero into a positive one, which deepEqual can distinguish.
function readSamples(pointer, length) {
    return Array.from(samplesAt(pointer, length), (sample) => sample + 0);
}

test("filter_allpass computes one allpass section", () => {
    assert.equal(sig.filter_allpass(1.0, 0.5, 0.25, 0.5), 0.875);
});

test("filter_halfbandFIR_interpolate returns the impulse response", () => {
    const taps = newSamples([0.5, -0.125]);
    const line = newSamples([0, 0, 0, 1, 0, 0, 0, 0, 0]);
    const out = newSilence(12);

    sig.filter_halfbandFIR_interpolate(taps, 2, line, 6, out);

    assert.deepEqual(readSamples(out, 12),
        [-0.125, 0, 0.5, 1, 0.5, 0, -0.125, 0, 0, 0, 0, 0]);
});

test("filter_halfbandFIR_decimate filters the even and odd lines", () => {
    const taps = newSamples([0.5, -0.125]);
    const evenLine = newSamples([0, 0, 0, 1, 0, 0, 0, 0, 0]);
    const oddLine = newSamples([0, 0, 1, 0, 0, 0, 0, 0]);
    const out = newSilence(6);

    sig.filter_halfbandFIR_decimate(taps, 2, evenLine, oddLine, 6, out);

    assert.deepEqual(readSamples(out, 6),
        [-0.0625, 0.25, 0.75, -0.0625, 0, 0]);
});

test("filter_halfbandIIR_interpolate returns both cascades' impulse " +
    "responses", () => {
    const coefficients = newSamples([0.25, 0.5]);
    const state = newSilence(4);
    const input = newSamples([1, 0, 0, 0]);
    const out = newSilence(8);

    sig.filter_halfbandIIR_interpolate(coefficients, 2, state, input, 4,
        out);

    assert.deepEqual(readSamples(out, 8), [0.25, 0.5, 0.9375, 0.75,
        -0.234375, -0.375, 0.05859375, 0.1875]);
});

test("filter_halfbandIIR_decimate delays the odd cascade by one sample",
    () => {
    const coefficients = newSamples([0.25, 0.5]);
    const state = newSilence(5);
    const input = newSamples([1, 1, 0, 0, 0, 0, 0, 0]);
    const out = newSilence(4);

    sig.filter_halfbandIIR_decimate(coefficients, 2, state, input, 4, out);

    assert.deepEqual(readSamples(out, 4),
        [0.125, 0.71875, 0.2578125, -0.158203125]);
});

const DESIGN_NAMES = ["fir60", "fir90", "iir60", "iir90"];

function getDesign(name) {
    return sig["oversampling_" + name]();
}

test("each design getter returns its own design", () => {
    const pointers = DESIGN_NAMES.map(
        (name) => Module.getPointer(getDesign(name)));

    assert.ok(pointers.every((pointer) => pointer !== 0));
    assert.equal(new Set(pointers).size, DESIGN_NAMES.length);
});

const WINDOW_LENGTH = 1024;
const WARMUP_LENGTH = 1024;
const SIGNAL_LENGTH = WARMUP_LENGTH + WINDOW_LENGTH;
const BLOCK_SIZE = 64;
const TONE_BIN = 107;

// The design's limits for the round-trip gain of a passband tone, in
// decibels.
const PASSBAND_RIPPLE_LIMITS = {
    fir60: 0.05,
    fir90: 0.005,
    iir60: 0.001,
    iir90: 0.001
};

// Returns a sine tone that completes a whole number of cycles in
// WINDOW_LENGTH samples.
function newTone(numCycles, amplitude) {
    return Float32Array.from({length: SIGNAL_LENGTH}, (unused, i) =>
        amplitude * Math.sin(2 * Math.PI * numCycles * i / WINDOW_LENGTH));
}

// Returns the magnitude of one DFT bin of a signal's last WINDOW_LENGTH
// samples.
function binMagnitude(signal, bin) {
    const window = signal.subarray(signal.length - WINDOW_LENGTH);
    let real = 0;
    let imaginary = 0;

    window.forEach((sample, i) => {
        const phase = 2 * Math.PI * bin * i / WINDOW_LENGTH;
        real += sample * Math.cos(phase);
        imaginary -= sample * Math.sin(phase);
    });

    return Math.hypot(real, imaginary);
}

function processInBlocks(signal, input, processBlock) {
    const output = new Float32Array(signal.length);

    for (let i = 0; i < signal.length; i += BLOCK_SIZE) {
        samplesAt(input, BLOCK_SIZE).set(signal.subarray(i, i + BLOCK_SIZE));
        output.set(samplesAt(processBlock(), BLOCK_SIZE), i);
    }

    return output;
}

for (const name of DESIGN_NAMES) {
    test("an Upsampler and a Downsampler of " + name +
        " pass a tone at unity gain", () => {
        const factor = 4;
        const status = sig.Status_new(allocator);
        const upsampler = sig.Upsampler_new(allocator, getDesign(name),
            factor, BLOCK_SIZE, status);
        assert.equal(status.result, Module.SIG_RESULT_SUCCESS);
        sig.Status_reset(status);
        const downsampler = sig.Downsampler_new(allocator, getDesign(name),
            factor, BLOCK_SIZE, status);
        assert.equal(status.result, Module.SIG_RESULT_SUCCESS);

        const signal = newTone(TONE_BIN, 0.5);
        const input = newSilence(BLOCK_SIZE);
        const oversampled = newSilence(BLOCK_SIZE * factor);
        const out = newSilence(BLOCK_SIZE);
        const output = processInBlocks(signal, input, () => {
            sig.Status_reset(status);
            sig.Upsampler_generate(upsampler, input, BLOCK_SIZE, oversampled,
                status);
            assert.equal(status.result, Module.SIG_RESULT_SUCCESS);
            sig.Status_reset(status);
            sig.Downsampler_generate(downsampler, oversampled, BLOCK_SIZE,
                out, status);
            assert.equal(status.result, Module.SIG_RESULT_SUCCESS);

            return out;
        });

        const gain = 20 * Math.log10(binMagnitude(output, TONE_BIN) /
            binMagnitude(signal, TONE_BIN));
        assert.ok(Math.abs(gain) <= PASSBAND_RIPPLE_LIMITS[name],
            "The round-trip gain is " + gain + " dB.");

        sig.Upsampler_destroy(allocator, upsampler);
        sig.Downsampler_destroy(allocator, downsampler);
    });
}

const CASCADE_NAMES = ["Upsampler", "Downsampler"];
const OBJECT_NAMES = ["Upsampler", "Downsampler", "Oversampler"];

for (const name of OBJECT_NAMES) {
    test(name + "_new reports a factor that is not supported", () => {
        const status = sig.Status_new(allocator);

        const object = sig[name + "_new"](allocator, getDesign("fir60"), 3,
            BLOCK_SIZE, status);

        assert.equal(Module.getPointer(object), 0);
        assert.equal(status.result, Module.SIG_ERROR_INVALID_ARGUMENT);
    });

    test(name + "_new reports an allocation that fails", () => {
        const smallAllocator = sig.TLSFAllocator_new(16 * 1024);
        const status = sig.Status_new(allocator);

        const object = sig[name + "_new"](smallAllocator,
            getDesign("fir90"), 16, 4096, status);

        assert.equal(Module.getPointer(object), 0);
        assert.equal(status.result, Module.SIG_ERROR_OUT_OF_MEMORY);
        sig.TLSFAllocator_destroy(smallAllocator);
    });

    test(name + "_destroy frees the object's memory", () => {
        const smallAllocator = sig.TLSFAllocator_new(64 * 1024);
        const status = sig.Status_new(allocator);

        for (let i = 0; i < 200; i++) {
            const object = sig[name + "_new"](smallAllocator,
                getDesign("fir90"), 4, BLOCK_SIZE, status);
            assert.equal(status.result, Module.SIG_RESULT_SUCCESS);
            sig[name + "_destroy"](smallAllocator, object);
        }

        sig.TLSFAllocator_destroy(smallAllocator);
    });
}

for (const name of CASCADE_NAMES) {
    test(name + "_generate reports a block that is too long", () => {
        const factor = 2;
        const status = sig.Status_new(allocator);
        const cascade = sig[name + "_new"](allocator, getDesign("iir60"),
            factor, BLOCK_SIZE, status);
        const length = BLOCK_SIZE + 1;
        const input = newSilence(length * factor);
        const out = newSilence(length * factor);

        sig[name + "_generate"](cascade, input, length, out, status);

        assert.equal(status.result, Module.SIG_ERROR_EXCEEDS_CAPACITY);
        sig[name + "_destroy"](allocator, cascade);
    });
}

for (const name of CASCADE_NAMES) {
    test(name + "_init clears the filters' memory", () => {
        const factor = 2;
        const length = BLOCK_SIZE * factor;
        const cascade = sig[name + "_new"](allocator, getDesign("iir90"),
            factor, BLOCK_SIZE, Module.NULL);
        const input = newSamples(newTone(TONE_BIN, 0.5).subarray(0, length));
        const out = newSilence(length);
        sig[name + "_generate"](cascade, input, BLOCK_SIZE, out,
            Module.NULL);

        sig[name + "_init"](cascade);

        sig.fillWithSilence(input, length);
        sig[name + "_generate"](cascade, input, BLOCK_SIZE, out,
            Module.NULL);
        assert.deepEqual(readSamples(out, BLOCK_SIZE),
            new Array(BLOCK_SIZE).fill(0));
        sig[name + "_destroy"](allocator, cascade);
    });
}

function newContext() {
    const audioSettings = sig.AudioSettings_new(allocator);
    audioSettings.blockSize = BLOCK_SIZE;

    return sig.SignalContext_new(allocator, audioSettings);
}

test("SignalContext_newOversampled scales the audio settings", () => {
    const context = newContext();
    const status = sig.Status_new(allocator);

    const oversampled = sig.SignalContext_newOversampled(allocator, context,
        4, status);

    assert.equal(status.result, Module.SIG_RESULT_SUCCESS);
    assert.equal(oversampled.audioSettings.sampleRate,
        context.audioSettings.sampleRate * 4);
    assert.equal(oversampled.audioSettings.blockSize, BLOCK_SIZE * 4);
    assert.equal(oversampled.audioSettings.numChannels,
        context.audioSettings.numChannels);
});

test("SignalContext_newOversampled reports a factor that is not supported",
    () => {
    const status = sig.Status_new(allocator);

    const oversampled = sig.SignalContext_newOversampled(allocator,
        newContext(), 3, status);

    assert.equal(Module.getPointer(oversampled), 0);
    assert.equal(status.result, Module.SIG_ERROR_INVALID_ARGUMENT);
});

test("SignalContext_destroyOversampled frees the context's memory", () => {
    const context = newContext();
    const smallAllocator = sig.TLSFAllocator_new(64 * 1024);
    const status = sig.Status_new(allocator);

    for (let i = 0; i < 20; i++) {
        const oversampled = sig.SignalContext_newOversampled(smallAllocator,
            context, 4, status);
        sig.SignalContext_destroyOversampled(smallAllocator, oversampled);
    }

    // Twenty contexts and this buffer do not fit in the allocator's heap.
    const buffer = sig.Buffer_new(smallAllocator, 10000);
    assert.notEqual(buffer.samples, 0);
    sig.TLSFAllocator_destroy(smallAllocator);
});

test("SoftClip_newOversampled reports a factor that is not supported", () => {
    const status = sig.Status_new(allocator);

    const softClip = sig.dsp.SoftClip_newOversampled(allocator, newContext(),
        getDesign("fir60"), 3, status);

    assert.equal(Module.getPointer(softClip), 0);
    assert.equal(status.result, Module.SIG_ERROR_INVALID_ARGUMENT);
});

test("only an oversampled SoftClip has an oversampler", () => {
    const context = newContext();
    const status = sig.Status_new(allocator);

    const oversampled = sig.dsp.SoftClip_newOversampled(allocator, context,
        getDesign("fir60"), 4, status);
    const plain = sig.dsp.SoftClip_new(allocator, context);

    assert.equal(status.result, Module.SIG_RESULT_SUCCESS);
    assert.notEqual(Module.getPointer(oversampled.oversampler), 0);
    assert.equal(Module.getPointer(plain.oversampler), 0);
    sig.dsp.SoftClip_destroy(allocator, oversampled);
    sig.dsp.SoftClip_destroy(allocator, plain);
});

test("Oversampler_init clears an oversampled SoftClip's filters", () => {
    const softClip = sig.dsp.SoftClip_newOversampled(allocator, newContext(),
        getDesign("iir90"), 4, Module.NULL);
    const input = newSamples(newTone(TONE_BIN, 0.5).subarray(0, BLOCK_SIZE));
    softClip.inputs.source = input;
    sig.dsp.SoftClip_generate(softClip);

    sig.Oversampler_init(softClip.oversampler);

    sig.fillWithSilence(input, BLOCK_SIZE);
    sig.dsp.SoftClip_generate(softClip);
    assert.deepEqual(readSamples(softClip.outputs.main, BLOCK_SIZE),
        new Array(BLOCK_SIZE).fill(0));
    sig.dsp.SoftClip_destroy(allocator, softClip);
});

for (const name of DESIGN_NAMES) {
    test("an oversampled region of " + name +
        " matches an oversampled SoftClip", () => {
        const factor = 4;
        const threshold = 0.5;
        const design = getDesign(name);
        const context = newContext();
        const status = sig.Status_new(allocator);
        const region = sig.SignalContext_newOversampled(allocator, context,
            factor, status);
        const input = newSilence(BLOCK_SIZE);

        const upsample = sig.dsp.Upsample_new(allocator, context, region,
            design, status);
        assert.equal(status.result, Module.SIG_RESULT_SUCCESS);
        sig.Status_reset(status);
        const softClip = sig.dsp.SoftClip_new(allocator, region);
        const downsample = sig.dsp.Downsample_new(allocator, context, region,
            design, status);
        assert.equal(status.result, Module.SIG_RESULT_SUCCESS);
        upsample.inputs.source = input;
        softClip.inputs.source = upsample.outputs.main;
        softClip.parameters.threshold = threshold;
        downsample.inputs.source = softClip.outputs.main;

        const oversampledSoftClip = sig.dsp.SoftClip_newOversampled(
            allocator, context, design, factor, status);
        oversampledSoftClip.inputs.source = input;
        oversampledSoftClip.parameters.threshold = threshold;

        const signal = newTone(TONE_BIN, 2.0);
        const actual = processInBlocks(signal, input, () => {
            sig.dsp.Upsample_generate(upsample);
            sig.dsp.SoftClip_generate(softClip);
            sig.dsp.Downsample_generate(downsample);

            return downsample.outputs.main;
        });
        const expected = processInBlocks(signal, input, () => {
            sig.dsp.SoftClip_generate(oversampledSoftClip);

            return oversampledSoftClip.outputs.main;
        });

        assert.ok(expected.some((sample) => sample !== 0));
        assert.deepEqual(actual, expected);
    });
}

const BOUNDARY_SIGNALS = [
    {name: "Upsample", cascade: "upsampler"},
    {name: "Downsample", cascade: "downsampler"}
];

for (const {name, cascade} of BOUNDARY_SIGNALS) {
    test(name + "_new reports contexts with the same block size", () => {
        const context = newContext();
        const status = sig.Status_new(allocator);

        const signal = sig.dsp[name + "_new"](allocator, context, context,
            getDesign("fir60"), status);

        assert.equal(Module.getPointer(signal), 0);
        assert.equal(status.result, Module.SIG_ERROR_INVALID_ARGUMENT);
    });

    test("a new " + name + " has a cascade", () => {
        const context = newContext();
        const region = sig.SignalContext_newOversampled(allocator, context,
            2, Module.NULL);

        const signal = sig.dsp[name + "_new"](allocator, context, region,
            getDesign("fir60"), Module.NULL);

        assert.notEqual(Module.getPointer(signal[cascade]), 0);
    });
}

test("Upsample_init connects the input to the context's silence", () => {
    const context = newContext();
    const region = sig.SignalContext_newOversampled(allocator, context, 2,
        Module.NULL);
    const upsample = sig.dsp.Upsample_new(allocator, context, region,
        getDesign("fir60"), Module.NULL);
    upsample.inputs.source = newSilence(BLOCK_SIZE);

    sig.dsp.Upsample_init(upsample, context);

    assert.equal(upsample.inputs.source, context.silence.outputs.main);
});

test("Downsample_init connects the input to the oversampled context's " +
    "silence", () => {
    const context = newContext();
    const region = sig.SignalContext_newOversampled(allocator, context, 2,
        Module.NULL);
    const downsample = sig.dsp.Downsample_new(allocator, context, region,
        getDesign("fir60"), Module.NULL);
    downsample.inputs.source = newSilence(BLOCK_SIZE * 2);

    sig.dsp.Downsample_init(downsample, context, region);

    assert.equal(downsample.inputs.source, region.silence.outputs.main);
});

for (const {name} of BOUNDARY_SIGNALS) {
    test(name + "_destroy frees the Signal's memory", () => {
        const context = newContext();
        const region = sig.SignalContext_newOversampled(allocator, context,
            4, Module.NULL);
        const smallAllocator = sig.TLSFAllocator_new(64 * 1024);
        const status = sig.Status_new(allocator);

        for (let i = 0; i < 200; i++) {
            const signal = sig.dsp[name + "_new"](smallAllocator, context,
                region, getDesign("fir90"), status);
            assert.equal(status.result, Module.SIG_RESULT_SUCCESS);
            sig.dsp[name + "_destroy"](smallAllocator, signal);
        }

        sig.TLSFAllocator_destroy(smallAllocator);
    });
}

test("samples_new allocates an array of the given length", () => {
    const smallAllocator = sig.TLSFAllocator_new(64 * 1024);

    assert.notEqual(sig.samples_new(smallAllocator, 1000), 0);
    // An array of this length does not fit in the allocator's heap.
    assert.equal(sig.samples_new(smallAllocator, 100000), 0);
    sig.TLSFAllocator_destroy(smallAllocator);
});

test("the half-band filter types have the values of the C enum", () => {
    assert.equal(Module.SIG_FILTER_HALFBAND_FIR, 0);
    assert.equal(Module.SIG_FILTER_HALFBAND_IIR, 1);
});
