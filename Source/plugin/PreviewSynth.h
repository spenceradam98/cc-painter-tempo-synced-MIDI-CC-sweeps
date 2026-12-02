// A small built-in saw synth so the painted CCs can be heard without routing MIDI anywhere
// (on by default in the standalone app). It listens to the painter's own output: CC 74 opens
// its low-pass, CC 71 adds resonance, CC 10 pans, CC 7 and CC 11 set level, CC 1 adds vibrato.
// Notes held on the input play a soft two-saw chord voice; with no notes held, a quiet drone
// on C2 plays while the transport runs so a sweep is always audible.
#pragma once

#include <array>
#include <cmath>
#include <cstdint>

namespace ccp
{
class PreviewSynth
{
public:
    void prepare (double sr)
    {
        sampleRate = sr;
        for (auto& v : voices) v = {};
        ic1 = ic2 = { 0.0f, 0.0f };
        cutoff = 0.5f; reso = 0.2f; pan = 0.5f; vol = 1.0f; expr = 1.0f; vib = 0.0f; vibPhase = 0.0;
        smoothCut = cutoff;
    }

    void controller (int cc, int value)
    {
        const float v = (float) value / 127.0f;
        switch (cc)
        {
            case 74: cutoff = v; break;
            case 71: reso = v; break;
            case 10: pan = v; break;
            case 7:  vol = v; break;
            case 11: expr = v; break;
            case 1:  vib = v; break;
            default: break;
        }
    }

    void noteOn (int pitch, int vel)
    {
        Voice* t = &voices[0];
        for (auto& v : voices) if (! v.active) { t = &v; break; }
        *t = {};
        t->active = true; t->pitch = pitch; t->gain = 0.12f * (0.4f + 0.6f * (float) vel / 127.0f);
        t->inc = 440.0 * std::pow (2.0, (pitch - 69) / 12.0) / sampleRate;
    }

    void noteOff (int pitch) { for (auto& v : voices) if (v.active && v.pitch == pitch) v.releasing = true; }
    void allOff() { for (auto& v : voices) v.releasing = true; }
    bool anyHeld() const { for (auto& v : voices) if (v.active && ! v.releasing) return true; return false; }

    void setDrone (bool on)
    {
        if (on && ! drone.active) { drone = {}; drone.active = true; drone.pitch = 36; drone.gain = 0.10f; drone.inc = 65.406 / sampleRate; }
        if (! on && drone.active) drone.releasing = true;
    }

    void render (float* left, float* right, int start, int num, float level)
    {
        constexpr double twoPi = 6.283185307179586;
        const float attack = 1.0f - (float) std::exp (-1.0 / (0.004 * sampleRate));
        const float release = (float) std::exp (-1.0 / (0.08 * sampleRate));
        const float glide = 1.0f - (float) std::exp (-1.0 / (0.002 * sampleRate));
        for (int i = start; i < start + num; ++i)
        {
            vibPhase += 5.5 / sampleRate; if (vibPhase >= 1.0) vibPhase -= 1.0;
            const double vibMul = 1.0 + 0.012 * vib * std::sin (twoPi * vibPhase);
            float s = 0.0f;
            auto run = [&] (Voice& v)
            {
                if (! v.active) return;
                if (v.releasing) v.env *= release; else v.env += attack * (1.0f - v.env);
                v.p1 += v.inc * vibMul;          if (v.p1 >= 1.0) v.p1 -= 1.0;
                v.p2 += v.inc * vibMul * 1.006;  if (v.p2 >= 1.0) v.p2 -= 1.0;
                s += (float) ((2.0 * v.p1 - 1.0) + (2.0 * v.p2 - 1.0)) * 0.5f * v.env * v.gain;
                if (v.releasing && v.env < 1.0e-4f) v.active = false;
            };
            for (auto& v : voices) run (v);
            run (drone);

            // TPT state-variable low-pass, cutoff 60 Hz .. 12 kHz (exponential), resonance from CC 71
            smoothCut += glide * (cutoff - smoothCut);
            const float fc = 60.0f * std::pow (200.0f, smoothCut);
            const float g = std::tan (3.14159265f * std::fmin (fc, 0.45f * (float) sampleRate) / (float) sampleRate);
            const float k = 2.0f - 1.9f * reso;
            const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
            const float v3 = s - ic2[0];
            const float v1 = a1 * ic1[0] + a2 * v3;
            const float v2 = ic2[0] + a2 * ic1[0] + a3 * v3;
            ic1[0] = 2.0f * v1 - ic1[0]; ic2[0] = 2.0f * v2 - ic2[0];
            const float y = std::tanh (v2 * 1.5f) * level * vol * expr;
            left[i] += y * std::sqrt (1.0f - pan);
            if (right != nullptr) right[i] += y * std::sqrt (pan);
        }
    }

private:
    struct Voice
    {
        bool active = false, releasing = false;
        int pitch = 0;
        float env = 0.0f, gain = 0.0f;
        double p1 = 0.0, p2 = 0.3, inc = 0.0;
    };
    std::array<Voice, 8> voices {};
    Voice drone;
    double sampleRate = 44100.0, vibPhase = 0.0;
    std::array<float, 2> ic1 {}, ic2 {};
    float cutoff = 0.5f, reso = 0.2f, pan = 0.5f, vol = 1.0f, expr = 1.0f, vib = 0.0f, smoothCut = 0.5f;
};
} // namespace ccp
