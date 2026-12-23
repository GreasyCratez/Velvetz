// VelvetzMic.cpp - Velvetz Mic: sends the audio of the track it is inserted on to the Velvetz string machine.
//
// SPDX-License-Identifier: MIT
//
// The MPC gives an instrument plugin no audio input, so Velvetz cannot hear a microphone by itself. Insert this effect
// on the track that has your voice (an audio track with the microphone as its input and monitoring on, or any track
// with a vocal sample), turn Voice up on Velvetz, and the chord you hold sings what you say.
//
//   Level : what is sent to Velvetz (-24 .. +24 dB)
//   Thru  : On = this track still sounds as usual; Off = the track is silent and only Velvetz sings it
//   Send  : Off = nothing is sent (the plugin just passes audio)
//
// One Velvetz Mic feeds every Velvetz in the project; with several running, the last one processed wins.
// The path is a small shared-memory ring (src/vz_bus.h): no allocation, locks or files in process().

#include "mpc_plugin.h"
#include "gc_preset_report.h"   // the MPC's knobs follow a preset pick
#include "../../src/vz_bus.h"

#include <cmath>

using namespace vz;

namespace {
enum P { kLevel = 0, kThru, kSend, kNumParams };
constexpr int kChunk = 512;
}

class VelvetzMic : public mpc::Plugin
{
public:
    VelvetzMic() : mpc::Plugin(makeInfo())
    {
        addParam(mpc::floatParam("level", "Level", -24.0f, 24.0f, 0.0f, "dB", 1));     // parameter 0: harmless when nudged
        addParam(mpc::boolParam("thru", "Thru", false));
        addParam(mpc::boolParam("send", "Send", true));
        writer_.id = bus_.newId();
        addProgram("Only The Chords", {0.0f, 0.0f, 1.0f});
        addProgram("Voice And Chords", {0.0f, 1.0f, 1.0f});
        addProgram("Quiet Mic +12 dB", {12.0f, 0.0f, 1.0f});
    }

    void prepare(double sampleRate, int maxBlockSize) override
    {
        (void)maxBlockSize;
        coef_ = 1.0f - std::exp(-1.0f / (0.02f * (float)sampleRate));
    }

    void reset() override { gain_ = std::pow(10.0f, get(kLevel) / 20.0f); thru_ = getBool(kThru) ? 1.0f : 0.0f; }

    void process(mpc::ProcessContext& ctx) override
    {
        const int total = ctx.numFrames;
        if (total <= 0 || ctx.numOutputs < 1) return;
        const float* inL = (ctx.inputs && ctx.numInputs > 0) ? ctx.inputs[0] : nullptr;
        const float* inR = (ctx.inputs && ctx.numInputs > 1 && ctx.inputs[1]) ? ctx.inputs[1] : inL;
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : nullptr;
        const float gT = std::pow(10.0f, get(kLevel) / 20.0f);
        const float tT = getBool(kThru) ? 1.0f : 0.0f;
        const bool send = getBool(kSend);
        for (int done = 0; done < total;)
        {
            const int n = total - done < kChunk ? total - done : kChunk;
            float sl[kChunk], sr[kChunk];
            for (int i = 0; i < n; ++i)
            {
                // processing is in place: read the inputs of a frame before writing its outputs
                const float l = inL ? inL[done + i] : 0.0f;
                const float r = inR ? inR[done + i] : l;
                gain_ += coef_ * (gT - gain_);
                thru_ += coef_ * (tT - thru_);
                sl[i] = l * gain_;
                sr[i] = r * gain_;
                outL[done + i] = l * thru_;
                if (outR) outR[done + i] = r * thru_;
            }
            if (send) writer_.write(bus_.bus(), sl, sr, n);
            done += n;
        }
    }

private:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Velvetz Mic";
        i.vendor = "GreasyCratez";
        i.uniqueId = MPC_FOURCC('V', 'v', 'M', 'c');
        i.version = 1000;
        i.isInstrument = false;
        i.numInputs = 2;
        i.numOutputs = 2;
        i.tailSamples = 1;
        return i;
    }

    Bus bus_;
    BusWriter writer_;
    float gain_ = 1.0f, thru_ = 1.0f, coef_ = 0.01f;
};

GC_PLUGIN_ENTRY(VelvetzMic)
