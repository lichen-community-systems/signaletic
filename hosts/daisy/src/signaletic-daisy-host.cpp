#include "../include/signaletic-daisy-host.hpp"

sig::libdaisy::PinInterrupts::Callback
    sig::libdaisy::PinInterrupts::callbacks[NUM_LINES] = {NULL};

void* sig::libdaisy::PinInterrupts::callbackData[NUM_LINES] = {NULL};

bool sig::libdaisy::PinInterrupts::Attach(dsy_gpio_pin pin,
    Callback callback, void* userData) {
    uint8_t line = pin.pin;
    if (line >= NUM_LINES) {
        return false;
    }

    if (callbacks[line] != NULL && (callbacks[line] != callback ||
        callbackData[line] != userData)) {
        return false;
    }

    callbackData[line] = userData;
    callbacks[line] = callback;

    IRQn_Type irq = InterruptForLine(line);
    HAL_NVIC_SetPriority(irq, 0, 0);
    HAL_NVIC_EnableIRQ(irq);

    return true;
}

void sig::libdaisy::PinInterrupts::Dispatch(uint8_t firstLine,
    uint8_t lastLine) {
    for (uint8_t line = firstLine; line <= lastLine; line++) {
        uint32_t lineMask = 1u << line;
        if (__HAL_GPIO_EXTI_GET_IT(lineMask)) {
            __HAL_GPIO_EXTI_CLEAR_IT(lineMask);
            Callback callback = callbacks[line];
            if (callback != NULL) {
                callback(callbackData[line]);
            }
        }
    }
}

bool sig::libdaisy::EdgeTimedGateInput::HasInputs() {
    for (uint8_t line = 0; line < PinInterrupts::NUM_LINES; line++) {
        if (PinInterrupts::callbacks[line] == OnPinInterrupt) {
            return true;
        }
    }

    return false;
}

bool sig::libdaisy::EdgeTimedGateInput::IsInputInterrupt(IRQn_Type irq) {
    for (uint8_t line = 0; line < PinInterrupts::NUM_LINES; line++) {
        if (PinInterrupts::callbacks[line] == OnPinInterrupt &&
            PinInterrupts::InterruptForLine(line) == irq) {
            return true;
        }
    }

    return false;
}

void sig::libdaisy::EdgeTimedGateInput::PrioritiseInterrupts() {
    if (!HasInputs()) {
        return;
    }

    uint32_t numInterrupts =
        ((SCnSCB->ICTR & SCnSCB_ICTR_INTLINESNUM_Msk) + 1) * 32;
    for (uint32_t i = 0; i < numInterrupts; i++) {
        IRQn_Type irq = (IRQn_Type) i;
        if (NVIC_GetPriority(irq) == 0 && !IsInputInterrupt(irq)) {
            HAL_NVIC_SetPriority(irq, 1, 0);
        }
    }
}

// These definitions replace the weak defaults in libDaisy's startup file,
// which halt the program. Lines 0 to 4 have a handler each, and lines 5 to
// 9 and lines 10 to 15 share one.
extern "C" void EXTI0_IRQHandler(void) {
    sig::libdaisy::PinInterrupts::Dispatch(0, 0);
}

extern "C" void EXTI1_IRQHandler(void) {
    sig::libdaisy::PinInterrupts::Dispatch(1, 1);
}

extern "C" void EXTI2_IRQHandler(void) {
    sig::libdaisy::PinInterrupts::Dispatch(2, 2);
}

extern "C" void EXTI3_IRQHandler(void) {
    sig::libdaisy::PinInterrupts::Dispatch(3, 3);
}

extern "C" void EXTI4_IRQHandler(void) {
    sig::libdaisy::PinInterrupts::Dispatch(4, 4);
}

extern "C" void EXTI9_5_IRQHandler(void) {
    sig::libdaisy::PinInterrupts::Dispatch(5, 9);
}

extern "C" void EXTI15_10_IRQHandler(void) {
    sig::libdaisy::PinInterrupts::Dispatch(10, 15);
}

void sig::libdaisy::DaisyHostAudioCallback(daisy::AudioHandle::InputBuffer in,
    daisy::AudioHandle::OutputBuffer out, size_t size) {
    struct sig_host_HardwareInterface* hardware =
        sig_host_getGlobalHardwareInterface();
    hardware->audioInputChannels = (float**) in;
    hardware->audioOutputChannels = (float**) out;

    // Invoke callback before evaluating the signal graph.
    hardware->onEvaluateSignals(size, hardware);

    // Evaluate the signal graph.
    struct sig_dsp_SignalEvaluator* evaluator = hardware->evaluator;
    evaluator->evaluate(evaluator);

    // Invoke the after callback.
    hardware->afterEvaluateSignals(size, hardware);
}
