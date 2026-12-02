// LV2 wrapper for the tone filter. Audacity loads LV2 plugins natively.
// Mono in / mono out: Audacity runs one instance per channel on stereo tracks.

#include "ToneFilterDSP.hpp"

#include <lv2/core/lv2.h>

#include <new>

#define TONEFILTER_URI "https://github.com/mashizora/AkToneFilter"

namespace
{
    enum Port : uint32_t
    {
        PORT_INPUT = 0,
        PORT_OUTPUT = 1,
        PORT_MIX = 2,
        PORT_LATENCY = 3,
    };

    struct Plugin
    {
        tonefilter::Processor processor;
        double sampleRate = 48000.0;

        const float *input = nullptr;
        float *output = nullptr;
        const float *mix = nullptr;
        float *latency = nullptr;
    };

    LV2_Handle instantiate(const LV2_Descriptor *, double rate, const char *, const LV2_Feature *const *)
    {
        auto *self = new (std::nothrow) Plugin();
        if (!self)
            return nullptr;
        self->sampleRate = rate;
        self->processor.prepare(rate);
        return self;
    }

    void connectPort(LV2_Handle instance, uint32_t port, void *data)
    {
        auto *self = static_cast<Plugin *>(instance);
        switch (port)
        {
        case PORT_INPUT: self->input = static_cast<const float *>(data); break;
        case PORT_OUTPUT: self->output = static_cast<float *>(data); break;
        case PORT_MIX: self->mix = static_cast<const float *>(data); break;
        case PORT_LATENCY: self->latency = static_cast<float *>(data); break;
        default: break;
        }
    }

    void activate(LV2_Handle instance)
    {
        auto *self = static_cast<Plugin *>(instance);
        self->processor.reset();
        if (self->latency)
            *self->latency = static_cast<float>(tonefilter::Processor::latency());
    }

    void run(LV2_Handle instance, uint32_t numFrames)
    {
        auto *self = static_cast<Plugin *>(instance);
        if (self->latency)
            *self->latency = static_cast<float>(tonefilter::Processor::latency());
        if (!self->input || !self->output || numFrames == 0)
            return;

        const float mix = self->mix ? *self->mix : 0.5f;
        self->processor.process(self->input, self->output, numFrames, mix);
    }

    void deactivate(LV2_Handle) {}

    void cleanup(LV2_Handle instance) { delete static_cast<Plugin *>(instance); }

    const void *extensionData(const char *) { return nullptr; }

    const LV2_Descriptor descriptor = {
        TONEFILTER_URI,
        instantiate,
        connectPort,
        activate,
        run,
        deactivate,
        cleanup,
        extensionData,
    };
}

LV2_SYMBOL_EXPORT const LV2_Descriptor *lv2_descriptor(uint32_t index)
{
    return index == 0 ? &descriptor : nullptr;
}
