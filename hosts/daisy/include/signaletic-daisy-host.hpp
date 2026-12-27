#pragma once

#include <libsignaletic.h>
#include "daisy.h"
#include "stm32h7xx_hal.h"

extern "C" {
#include "util/hal_map.h"
}
#include "signaletic-host.h"

namespace sig {
namespace libdaisy {

struct Normalization {
    float scale;
    float offset;
};

static constexpr struct Normalization NO_NORMALIZATION = {
    .scale = 1.0f,
    .offset = 0.0f
};

static constexpr struct Normalization UNI_TO_BIPOLAR = {
    .scale = 2.0f,
    .offset = -1.0f
};

static constexpr struct Normalization BI_TO_UNIPOLAR = {
    .scale = 0.5f,
    .offset = 0.5f
};

static constexpr struct Normalization INVERT = {
    .scale = -1.0f,
    .offset = 0.0f
};

static constexpr struct Normalization INV_UNI_TO_BIPOLAR = {
    .scale = -2.0f,
    .offset = 1.0f
};

static constexpr struct Normalization INV_BI_TO_UNIPOLAR = {
    .scale = -0.5f,
    .offset = 0.5f
};

struct ADCMuxSpec {
    uint8_t numMuxChannels;
    dsy_gpio_pin selA;
    dsy_gpio_pin selB;
    dsy_gpio_pin selC;
};

static constexpr struct ADCMuxSpec NO_MUX = {
    .numMuxChannels = 0,
    .selA = {DSY_GPIOX, 0},
    .selB = {DSY_GPIOX, 0},
    .selC = {DSY_GPIOX, 0}
};

struct ADCChannelSpec {
    dsy_gpio_pin pin;
    struct Normalization normalization;
    struct ADCMuxSpec mux;
};

template<typename T, size_t size> class InputBank {
    public:
        T* inputs;
        float values[size] = {0.0};

        inline void Read() {
            for (size_t i = 0; i < size; i++) {
                values[i] = inputs[i].Value();
            }
        }
};

template<typename T, size_t size> class OutputBank {
    public:
        T* outputs;
        float values[size];
        inline void Write() {
            for (size_t i = 0; i < size; i++) {
                outputs[i].Write(values[i]);
            }
        }
};

class BaseAnalogInput {
    public:
        uint16_t* adcPtr;
        float scale = 1.0f;
        float offset = 0.0f;

        void Init(daisy::AdcHandle* adc, ADCChannelSpec spec, int adcChannel) {
            adcPtr = adc->GetPtr(adcChannel);
            InitNormalization(spec);
        }

        void InitMux(daisy::AdcHandle* adc, ADCChannelSpec spec, int adcChannel,
            int muxChannel) {
            adcPtr = adc->GetMuxPtr(adcChannel, muxChannel);
            InitNormalization(spec);
        }

        void InitNormalization(ADCChannelSpec spec) {
            scale = spec.normalization.scale;
            offset = spec.normalization.offset;
        }
};

class AnalogInput : public BaseAnalogInput {
    public:
        /**
         * @brief Returns the value of the ADC channel as a float
         * scaled to a range of -1.0 to 1.0f.
         *
         * @return float the ADC channel's current value
         */
        inline float Value() {
            float converted = sig_uint16ToBipolar(*adcPtr);
            float normalized =  converted * scale + offset;
            return normalized;
        }
};

class UnipolarAnalogInput : public BaseAnalogInput {
    public:
        /**
         * @brief Returns the inverted value of the ADC channel as
         * a float scaled to the range of 0.0 to 1.0f.
         *
         * @return float the ADC channel's current value
         */
        inline float Value() {
            return sig_uint16ToUnipolar(*adcPtr);
        }
};

class InvertedAnalogInput : public BaseAnalogInput {
    public:
        /**
         * @brief Returns the inverted value of the ADC channel as
         * a float scaled to the range of -1.0 to 1.0f.
         *
         * @return float the ADC channel's current value
         */
        inline float Value() {
            float converted = sig_invUint16ToBipolar(*adcPtr);
            return converted;
        }
};

template<typename T, size_t numInputs>
    class ADCController {
    public:
        daisy::AdcHandle* adcHandle;
        T inputs[numInputs];
        InputBank<T, numInputs> channelBank;

        void Init(daisy::AdcHandle* inAdcHandle, ADCChannelSpec* channelSpecs,
            size_t numADCChannels) {
            adcHandle = inAdcHandle;

            daisy::AdcChannelConfig adcConfigs[numADCChannels];
            for (size_t i = 0; i < numADCChannels; i++) {
                ADCChannelSpec spec = channelSpecs[i];
                if (spec.mux.numMuxChannels > 0) {
                    adcConfigs[i].InitMux(spec.pin, spec.mux.numMuxChannels,
                        spec.mux.selA, spec.mux.selB, spec.mux.selC);
                } else {
                    adcConfigs[i].InitSingle(spec.pin);
                }
            }

            adcHandle->Init(adcConfigs, numADCChannels);

            size_t inputIdx = 0;
            for (size_t i = 0; i < numADCChannels; i++) {
                ADCChannelSpec spec = channelSpecs[i];
                if (spec.mux.numMuxChannels > 0) {
                    for (size_t j = 0; j < spec.mux.numMuxChannels; j++) {
                        inputs[inputIdx].InitMux(adcHandle, spec, i, j);
                        inputIdx++;
                    }
                } else {
                    inputs[inputIdx].Init(adcHandle, spec, i);
                    inputIdx++;
                }
            }

            channelBank.inputs = inputs;
        }

        void Start() {
            adcHandle->Start();
        }

        void Stop() {
            adcHandle->Stop();
        }

        inline void Read() {
            channelBank.Read();
        }
};

class BaseAnalogOutput {
    public:
        float scale = 1.0f;
        float offset = 0.0f;
};

class BufferedAnalogOutput : public BaseAnalogOutput{
    public:
        uint16_t* dacOutputs;
        size_t channel;

        void Init(uint16_t* inDACOutputs, size_t inChannel,
            struct Normalization normalization = NO_NORMALIZATION) {
            dacOutputs = inDACOutputs;
            channel = inChannel;
            scale = normalization.scale;
            offset = normalization.offset;
        }

        inline void Write(float value) {
            float normalizedValue = value * scale + offset;
            dacOutputs[channel] = sig_unipolarToUint12(normalizedValue);
        }
};

// TODO: Probably worth parameterizing the write strategy,
// though it will make for quite long templated definitions,
// e.g. OutputBank<AnalogOutput<BipolarInvertedWriter>> dacOutputBank;
class BipolarInvertedBufferedAnalogOutput : public BufferedAnalogOutput{
    public:
        inline void Write(float value) {
            float normalizedValue = value * scale + offset;
            dacOutputs[channel] = sig_bipolarToInvUint12(normalizedValue);
        }
};

class PollingAnalogOutput : public BaseAnalogOutput {
    public:
        daisy::DacHandle* dac;
        size_t channel;

        void Init(daisy::DacHandle* inDAC, size_t inChannel,
            struct Normalization normalization = NO_NORMALIZATION) {
            dac = inDAC;
            channel = inChannel;
            scale = normalization.scale;
            offset = normalization.offset;
        }

        inline void Write(float value) {
            float normalizedValue = value * scale + offset;
            uint16_t convertedValue = sig_unipolarToUint12(normalizedValue);
            dac->WriteValue(static_cast<daisy::DacHandle::Channel>(channel),
                convertedValue);
        }
};

class GPIO {
    public:
        dsy_gpio gpio;

        void Init(dsy_gpio_pin pin, dsy_gpio_mode mode, dsy_gpio_pull pull) {
            gpio.pin = pin;
            gpio.mode = mode;
            gpio.pull = pull;

            dsy_gpio_init(&gpio);
        }
};

class GPIOInput : public GPIO {
    public:
        inline float Value() {
            return (float) dsy_gpio_read(&gpio);
        }
};

class GPIOOutput : public GPIO {
    public:
        inline void Write(float value) {
            dsy_gpio_write(&gpio, (uint8_t) value);
        }
};


class GateInput {
    public:
        GPIOInput gpioSource;

        void Init(dsy_gpio_pin pin) {
            gpioSource.Init(pin, DSY_GPIO_MODE_INPUT, DSY_GPIO_PULLUP);
        }

        inline float Value() {
            return !gpioSource.Value();
        }
};

/**
 * @brief Calls a function for a pin interrupt line when it is triggered.
 */
class PinInterrupts {
    public:
        /**
         * @brief The function to call.
         *
         * This callback is invoked within the pin interrupt handler.
         *
         * @param userData the user context
         */
        typedef void (*Callback)(void* userData);

        /**
         * @brief The number of pin interrupt lines.
         */
        static const uint8_t NUM_LINES = 16;

        /**
         * @brief The callbacks attached to each line.
         */
        static Callback callbacks[NUM_LINES];

        /**
         * @brief The callback userData for each line.
         */
        static void* callbackData[NUM_LINES];

        /**
         * @brief Attaches a callback to a pin's interrupt line and enables
         * the line's interrupt at priority 0.
         *
         * @param pin the pin
         * @param callback the function to call when the line triggers
         * @param userData the value to pass to the callback
         * @return false if a different callback or value is already
         * attached to the pin's line
         */
        static bool Attach(dsy_gpio_pin pin, Callback callback,
            void* userData);

        /**
         * @brief Clears all pending line in a range, and calls the line's
         * callback.
         *
         * @param firstLine the first line of the range
         * @param lastLine the last line of the range
         */
        static void Dispatch(uint8_t firstLine, uint8_t lastLine);

        /**
         * @brief Returns the interrupt for a pin interrupt line.
         *
         * @param line the pin interrupt line
         * @return the interrupt
         */
        static IRQn_Type InterruptForLine(uint8_t line) {
            static const IRQn_Type LOW_LINE_INTERRUPTS[5] = {
                EXTI0_IRQn, EXTI1_IRQn, EXTI2_IRQn, EXTI3_IRQn, EXTI4_IRQn
            };

            if (line < 5) {
                return LOW_LINE_INTERRUPTS[line];
            }

            return line < 10 ? EXTI9_5_IRQn : EXTI15_10_IRQn;
        }
};

/**
 * @brief A sample-accurate gate input that records clock edges for a block.
 *
 * To prevent jitter, a pin interrupt records the time of each
 * edge and places the edges on the matching samples in the next
 * block. As a result, the gate is delayed by a block.
 *
 * The pin interrupt has top priority so that it can interrupt the
 * audio callback.
 *
 * Slow or noisy edges can switch the pin several times in quick succession.
 * The gate ignores any transitions that occur within the holdoff time of
 * the previous one. It follows a square clock up to a frequency of
 * 1 / (2 x holdoff), which is 1 kHz for the default holdoff.
 */
class EdgeTimedGateInput {
    public:
        /**
         * @brief The maximum block size in samples.
         */
        static const size_t MAX_BLOCK_SIZE = 256;

        /**
         * @brief The maximum number of edges that can be recorded between reads.
         */
        static const size_t MAX_EDGES = 64;

        /**
         * @brief Samples for the most recent block.
         */
        float samples[MAX_BLOCK_SIZE] = {0.0f};

        /**
         * @brief The value of the gate at the end of the most recent black.
         */
        float state = 0.0f;

        /**
         * @brief Initialises an EdgeTimedGateInput.
         *
         * @param inPin the pin
         * @param inHoldoff the time after each transition during which the
         * gate ignores further transitions, in seconds
         * @return false if another gate input or callback already uses the
         * pin's interrupt line, in which case this gate was not initialized
         */
        bool Init(dsy_gpio_pin inPin, float inHoldoff = 0.0005f) {
            if (!PinInterrupts::Attach(inPin, OnPinInterrupt, this)) {
                return false;
            }

            gpio.pin = inPin;
            gpio.mode = DSY_GPIO_MODE_INPUT;
            gpio.pull = DSY_GPIO_PULLUP;
            dsy_gpio_init(&gpio);

            holdoff = (uint32_t) (inHoldoff *
                (float) daisy::System::GetTickFreq());

            __HAL_RCC_SYSCFG_CLK_ENABLE();
            GPIO_InitTypeDef init = {};
            init.Pin = dsy_hal_map_get_pin(&gpio.pin);
            init.Mode = GPIO_MODE_IT_RISING_FALLING;
            init.Pull = GPIO_PULLUP;
            init.Speed = GPIO_SPEED_FREQ_LOW;
            HAL_GPIO_Init(dsy_hal_map_get_port(&gpio.pin), &init);

            return true;
        }

        /**
         * @brief Fills samples for the next block from the edges
         * found during the previous block.
         *
         * Called at the start of each audio callback.
         *
         * @param blockSize the number of samples in the block, up to
         * MAX_BLOCK_SIZE
         */
        void Read(size_t blockSize) {
            if (blockSize > MAX_BLOCK_SIZE) {
                blockSize = MAX_BLOCK_SIZE;
            }

            bool isPinHigh = !dsy_gpio_read(&gpio);
            uint32_t now = daisy::System::GetTick();

            if (!hasPreviousBlockTime) {
                previousBlockTime = now;
                hasPreviousBlockTime = true;
                readIndex = writeIndex;
                SetState(isPinHigh, now);
                FillSamples(0, blockSize);
                return;
            }

            uint32_t blockDuration = now - previousBlockTime;
            uint32_t endIndex = writeIndex;
            if (endIndex - readIndex > MAX_EDGES) {
                readIndex = endIndex - MAX_EDGES;
            }

            size_t position = 0;
            while (readIndex != endIndex) {
                uint32_t time = edgeTimes[readIndex % MAX_EDGES];
                uint32_t timeIntoBlock = time - previousBlockTime;
                // Edges that occurred after the start of this callback
                // belong to the next block.
                if (timeIntoBlock > blockDuration) {
                    break;
                }

                bool isHigh = edgeIsHigh[readIndex % MAX_EDGES];
                readIndex++;

                if (time - lastTransitionTime < holdoff ||
                    isHigh == (state > 0.0f)) {
                    continue;
                }

                size_t edgePosition = SampleForTime(timeIntoBlock,
                    blockDuration, blockSize);
                FillSamples(position, edgePosition);
                position = edgePosition;
                SetState(isHigh, time);
            }

            FillSamples(position, blockSize);

            if (isPinHigh != (state > 0.0f) &&
                now - lastTransitionTime >= holdoff) {
                SetState(isPinHigh, now);
                samples[blockSize - 1] = state;
            }

            previousBlockTime = now;
        }

        /**
         * @brief Increases the priority of the gate input pin interrupts
         * above all other interrupts.
         *
         * In practice, this sets all interrupts that were at priority 0 to priority 1,
         * except those of the gate inputs. Afterwards, only those pin interrupts can interrupt
         * the audio callback, and the other interrupts keep their order. Does
         * nothing if a gate input hasn't been initialised.
         */
        static void PrioritiseInterrupts();

        /**
         * @brief The gate's pin.
         */
        dsy_gpio gpio;

        /**
         * @brief The holdoff time in system ticks.
         */
        uint32_t holdoff = 0;

        /**
         * @brief The time of the gate's most recent transition in system ticks.
         */
        uint32_t lastTransitionTime = 0;

        /**
         * @brief The time when the previous block was read in system ticks.
         */
        uint32_t previousBlockTime = 0;

        /**
         * @brief Whether a block has been read yet.
         *
         */
        bool hasPreviousBlockTime = false;

        /**
         * @brief The time of the most recent edge recorded by the
         * interrupt handler, in system ticks.
         */
        volatile uint32_t lastEdgeTime = 0;

        /**
         * @brief The time of each recorded edge in system ticks.
         */
        volatile uint32_t edgeTimes[MAX_EDGES] = {0};

        /**
         * @brief Whether the gate was high after each recorded edge.
         */
        volatile bool edgeIsHigh[MAX_EDGES] = {false};

        /**
         * @brief The number of edges recorded by the interrupt handler.
         */
        volatile uint32_t writeIndex = 0;

        /**
         * @brief The number of recorded edges that have been processed.
         *
         */
        uint32_t readIndex = 0;

        /**
         * @brief Passes a pin interrupt to its gate input.
         *
         * @param userData the gate input
         */
        static void OnPinInterrupt(void* userData) {
            static_cast<EdgeTimedGateInput*>(userData)->OnEdge();
        }

        /**
         * @brief Records the time and level of an edge.
         *
         * Called from the pin's interrupt handler.
         * An edge within the holdoff time of the previous recorded edge
         * will not be recorded.
         */
        inline void OnEdge() {
            uint32_t time = daisy::System::GetTick();
            if (time - lastEdgeTime < holdoff) {
                return;
            }
            lastEdgeTime = time;

            uint32_t index = writeIndex;
            edgeTimes[index % MAX_EDGES] = time;
            // The gate input is inverted, so a low pin is a high gate.
            edgeIsHigh[index % MAX_EDGES] = !dsy_gpio_read(&gpio);
            writeIndex = index + 1;
        }

        /**
         * @brief Returns whether one or more gate inputs have been initialised.
         *
         * @return true if a gate input uses a pin interrupt line
         */
        static bool HasInputs();

        /**
         * @brief Returns whether an interrupt serves the line of a gate input.
         *
         * @param irq the interrupt
         * @return true if the interrupt is the pin interrupt of a gate
         * input's line
         */
        static bool IsInputInterrupt(IRQn_Type irq);

        inline void SetState(bool isHigh, uint32_t time) {
            state = isHigh ? 1.0f : 0.0f;
            lastTransitionTime = time;
        }

        inline void FillSamples(size_t start, size_t end) {
            for (size_t i = start; i < end; i++) {
                samples[i] = state;
            }
        }

        static inline size_t SampleForTime(uint32_t timeIntoBlock,
            uint32_t blockDuration, size_t blockSize) {
            if (blockDuration == 0) {
                return 0;
            }

            size_t sample = (size_t) (((uint64_t) timeIntoBlock *
                (uint64_t) blockSize) / (uint64_t) blockDuration);

            return sample < blockSize ? sample : blockSize - 1;
        }
};

class Toggle {
    public:
        uint32_t previousDebounce;
        uint8_t state;
        dsy_gpio gpio;

        void Init(dsy_gpio_pin pin) {
            previousDebounce = daisy::System::GetNow();
            state = 0x00;
            gpio.pin = pin;
            gpio.mode = DSY_GPIO_MODE_INPUT;
            gpio.pull = DSY_GPIO_PULLUP;
            dsy_gpio_init(&gpio);
        }

        inline float Value() {
            // See https://www.ganssle.com/debouncing-pt2.htm
            // for a good overview of debouncing algorithms.
            uint32_t now = daisy::System::GetNow();
            if (now - previousDebounce >= 1) {
                state = (state << 1) | !dsy_gpio_read(&gpio);
                previousDebounce = now;
            }
            return (float) state == 0xff;
        }
};

class TriSwitch {
    public:
        Toggle switchA;
        Toggle switchB;

        void Init(dsy_gpio_pin pins[2]) {
            switchA.Init(pins[0]);
            switchB.Init(pins[1]);
        }

        void Init(dsy_gpio_pin pinA, dsy_gpio_pin pinB) {
            switchA.Init(pinA);
            switchB.Init(pinB);
        }

        inline float Value() {
            return switchA.Value() + -switchB.Value();
        }
};

class Encoder {
    public:
        uint32_t previousDebounce;
        uint8_t a;
        uint8_t b;
        dsy_gpio gpioA;
        dsy_gpio gpioB;

        void Init(dsy_gpio_pin pinA, dsy_gpio_pin pinB) {
            gpioA.pin = pinA;
            gpioA.mode = DSY_GPIO_MODE_INPUT;
            gpioA.pull = DSY_GPIO_PULLUP;

            gpioB.pin = pinB;
            gpioB.mode = DSY_GPIO_MODE_INPUT;
            gpioB.pull = DSY_GPIO_PULLUP;

            dsy_gpio_init(&gpioA);
            dsy_gpio_init(&gpioB);

            previousDebounce = daisy::System::GetNow();
            a = 255;
            b = 255;
        }

        inline float Value() {
            uint32_t now = daisy::System::GetNow();
            float increment = 0.0f;

            if (now - previousDebounce >= 1) {
                a = (a << 1) | dsy_gpio_read(&gpioA);
                b = (b << 1) | dsy_gpio_read(&gpioB);
                uint8_t aMasked = a & 3;
                uint8_t bMasked = b & 3;

                if (aMasked == 2 && bMasked == 0) {
                    increment = 1.0f;
                } else if (bMasked == 2 && aMasked == 0) {
                    increment = -1.0f;
                }

                previousDebounce = now;
            }

            return increment;
        }
};


void DaisyHostAudioCallback(daisy::AudioHandle::InputBuffer in,
    daisy::AudioHandle::OutputBuffer out, size_t size);

template<typename T> class DaisyHost {
    public:
        T device;
        struct sig_AudioSettings* audioSettings;

        void Init(struct sig_AudioSettings* inAudioSettings,
            struct sig_dsp_SignalEvaluator* evaluator) {
            audioSettings = inAudioSettings;
            device.Init(audioSettings, evaluator);
            sig_host_registerGlobalHardwareInterface(&device.hardware);
        }

        void Start() {
            EdgeTimedGateInput::PrioritiseInterrupts();
            device.Start(DaisyHostAudioCallback);
        }

        void Stop() {
            device.Stop();
            device.board.audio.Stop();
        }
};
};
};
