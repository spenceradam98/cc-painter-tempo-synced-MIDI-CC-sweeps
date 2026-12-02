#include "Engine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace ccp
{
namespace
{
constexpr double kLengths[NumLengths] = { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0, 64.0, 128.0 };
const char* const kLengthNames[NumLengths] = { "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars", "32 bars" };

float clamp01 (float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

uint32_t hash32 (uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352dU;
    x ^= x >> 15; x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}
} // namespace

double lengthInBeats (int index) { return kLengths[std::clamp (index, 0, NumLengths - 1)]; }
const char* lengthName (int index) { return kLengthNames[std::clamp (index, 0, NumLengths - 1)]; }

float drawValue (const LaneShape& s, double pos)
{
    const double x = std::clamp (pos, 0.0, 1.0) * (DrawPoints - 1);
    const int i = std::min ((int) x, DrawPoints - 2);
    const float f = (float) (x - i);
    return s.draw[(size_t) i] + (s.draw[(size_t) i + 1] - s.draw[(size_t) i]) * f;
}

float randomValue (uint32_t seed, int64_t cycle, int step)
{
    const uint32_t h = hash32 (seed * 0x9e3779b9U ^ hash32 ((uint32_t) cycle * 0x85ebca6bU ^ (uint32_t) (cycle >> 32)) ^ hash32 ((uint32_t) step + 0x632be5abU));
    return (float) (h >> 8) / 16777215.0f;
}

float shapeValue (const LaneSettings& l, const LaneShape& s, double pos, int64_t cycle)
{
    pos = std::clamp (pos, 0.0, 1.0);
    const int steps = std::clamp (l.steps, 1, MaxSteps);
    const int idx = std::min (steps - 1, (int) (pos * steps + 1.0e-7));   // epsilon: land on the beat despite rounding
    switch (l.mode)
    {
        case Mode::Steps:  return clamp01 (s.steps[(size_t) idx]);
        case Mode::Random: return randomValue (s.seed, cycle, idx);
        case Mode::Draw:
        default:           return clamp01 (drawValue (s, pos));
    }
}

int scaleToCC (float v, float depth, int lo, int hi)
{
    lo = std::clamp (lo, 0, 127);
    hi = std::clamp (hi, 0, 127);
    const float x = (float) lo + (float) (hi - lo) * clamp01 (v) * clamp01 (depth);
    return std::clamp ((int) std::lround (x), 0, 127);
}

// ---- shape generators -------------------------------------------------------------------------

const char* shapeName (ShapeKind k)
{
    static const char* const names[] = { "Ramp Up", "Ramp Down", "Triangle", "Sine", "Square", "Exp Rise", "Exp Fall", "Wobble", "Flat" };
    return names[std::clamp ((int) k, 0, (int) ShapeKind::NumKinds - 1)];
}

void fillDraw (LaneShape& s, ShapeKind k)
{
    constexpr double twoPi = 6.283185307179586;
    for (int i = 0; i < DrawPoints; ++i)
    {
        const double x = (double) i / (DrawPoints - 1);
        double v = 0.0;
        switch (k)
        {
            case ShapeKind::RampUp:   v = x; break;
            case ShapeKind::RampDown: v = 1.0 - x; break;
            case ShapeKind::Triangle: v = x < 0.5 ? 2.0 * x : 2.0 - 2.0 * x; break;
            case ShapeKind::Sine:     v = 0.5 - 0.5 * std::cos (twoPi * x); break;
            case ShapeKind::Square:   v = x < 0.5 ? 1.0 : 0.0; break;
            case ShapeKind::ExpRise:  v = (std::exp (4.0 * x) - 1.0) / (std::exp (4.0) - 1.0); break;
            case ShapeKind::ExpFall:  v = (std::exp (-5.0 * x) - std::exp (-5.0)) / (1.0 - std::exp (-5.0)); break;
            case ShapeKind::Wobble:   v = 0.5 - 0.5 * std::cos (twoPi * 2.0 * x) * (1.0 - 0.3 * x); break;
            case ShapeKind::Flat:
            default:                  v = 0.5; break;
        }
        s.draw[(size_t) i] = clamp01 ((float) v);
    }
}

const char* stepKindName (StepKind k)
{
    static const char* const names[] = { "Ladder", "Alternate", "Accents", "Random Fill" };
    return names[std::clamp ((int) k, 0, (int) StepKind::NumKinds - 1)];
}

void fillSteps (LaneShape& s, StepKind k, uint32_t seed)
{
    for (int i = 0; i < MaxSteps; ++i)
    {
        float v = 0.0f;
        switch (k)
        {
            case StepKind::Ladder:     v = (float) (i % 16) / 15.0f; break;
            case StepKind::Alternate:  v = (i % 2 == 0) ? 0.85f : 0.25f; break;
            case StepKind::Accent:     v = (i % 4 == 0) ? 1.0f : ((i % 4 == 2) ? 0.55f : 0.2f); break;
            case StepKind::RandomFill:
            default:                   v = randomValue (seed, 0, i); break;
        }
        s.steps[(size_t) i] = v;
    }
}

// ---- state text -----------------------------------------------------------------------------

std::string encodeShape (const LaneShape& s)
{
    std::string out = "v1;d=";
    char buf[16];
    for (int i = 0; i < DrawPoints; ++i)
    {
        std::snprintf (buf, sizeof buf, i ? ",%d" : "%d", (int) std::lround (clamp01 (s.draw[(size_t) i]) * 1000.0f));
        out += buf;
    }
    out += ";s=";
    for (int i = 0; i < MaxSteps; ++i)
    {
        std::snprintf (buf, sizeof buf, i ? ",%d" : "%d", (int) std::lround (clamp01 (s.steps[(size_t) i]) * 1000.0f));
        out += buf;
    }
    std::snprintf (buf, sizeof buf, ";r=%u", (unsigned) s.seed);
    out += buf;
    return out;
}

bool decodeShape (const std::string& text, LaneShape& result)
{
    if (text.rfind ("v1;", 0) != 0) return false;
    LaneShape s = result;
    auto readList = [&] (const std::string& key, float* dst, int count) -> bool
    {
        const auto at = text.find (";" + key + "=");
        if (at == std::string::npos) return false;
        std::istringstream in (text.substr (at + key.size() + 2));
        for (int i = 0; i < count; ++i)
        {
            int v = 0;
            if (! (in >> v)) return false;
            dst[i] = clamp01 ((float) v / 1000.0f);
            if (i + 1 < count && in.get() != ',') return false;
        }
        return true;
    };
    if (! readList ("d", s.draw.data(), DrawPoints)) return false;
    if (! readList ("s", s.steps.data(), MaxSteps)) return false;
    const auto r = text.find (";r=");
    if (r == std::string::npos) return false;
    s.seed = (uint32_t) std::strtoul (text.c_str() + r + 3, nullptr, 10);
    result = s;
    return true;
}

// ---- engine -----------------------------------------------------------------------------------

void Engine::prepare (double sampleRate)
{
    sr = sampleRate > 0 ? sampleRate : 48000.0;
    reset();
}

void Engine::reset()
{
    sampleClock = 0;
    freeBeats = 0.0;
    tickCountdown = 0;
    noteStart.fill (-1);
    smoothed.fill (0.0f);
    haveSmoothed.fill (false);
    lastSent.fill (-1);
    lastSentAt.fill (INT64_MIN / 2);
    lastChannel.fill (0);
    lastCC.fill (-1);
    for (int i = 0; i < NumLanes; ++i)
    {
        uiPos[(size_t) i].store (0.0f);
        uiValue[(size_t) i].store (-1);
        uiRunning[(size_t) i].store (false);
    }
}

bool Engine::takeLearned (int& lane, int& cc, int& channel)
{
    const int l = learnedLane.exchange (-1);
    if (l < 0) return false;
    lane = l; cc = learnedCC.load(); channel = learnedChannel.load();
    return true;
}

bool Engine::laneUsesCC (int channel, int cc) const
{
    for (const auto& l : lanes)
        if (l.on && l.channel == channel && l.cc == cc) return true;
    return false;
}

void Engine::evaluate (int lane, int offset, double beats, bool running, bool snap, std::vector<MidiMsg>& out)
{
    const auto& l = lanes[(size_t) lane];
    const size_t i = (size_t) lane;
    if (! l.on || ! running)
    {
        uiRunning[i].store (false);
        return;
    }

    const double len = lengthInBeats (l.length);
    double pos;
    int64_t cycle;
    if (l.retrig == Retrig::OneShot)
    {
        pos = std::min (beats / len, 1.0) + l.phase;
        if (pos > 1.0) pos -= 1.0;
        cycle = 0;
    }
    else
    {
        const double x = beats / len + l.phase;
        cycle = (int64_t) std::floor (x + 1.0e-9);
        pos = std::max (0.0, x - (double) cycle);
    }

    const float target = shapeValue (l, shapes[i], pos, cycle);
    const double tau = (double) l.smooth * (double) l.smooth;   // seconds
    if (snap || ! haveSmoothed[i] || tau < 1.0e-4)
        smoothed[i] = target;
    else
        smoothed[i] += (float) (1.0 - std::exp (-(double) TickSamples / (tau * sr))) * (target - smoothed[i]);
    haveSmoothed[i] = true;

    const float depth = l.depth * (l.followBuild ? global.build : 1.0f);
    const int value = scaleToCC (smoothed[i], depth, l.lo, l.hi);
    const int64_t now = sampleClock + offset;
    const bool retarget = l.channel != lastChannel[i] || l.cc != lastCC[i];

    if (value != lastSent[i] || retarget)
    {
        const bool tooSoon = global.hardwareRate && (double) (now - lastSentAt[i]) < 0.004 * sr;
        if (! tooSoon || retarget)
        {
            MidiMsg m;
            m.offset = offset;
            m.status = (uint8_t) (0xB0 | (std::clamp (l.channel, 1, 16) - 1));
            m.d1 = (uint8_t) std::clamp (l.cc, 0, 127);
            m.d2 = (uint8_t) value;
            out.push_back (m);
            lastSent[i] = value;
            lastSentAt[i] = now;
            lastChannel[i] = l.channel;
            lastCC[i] = l.cc;
        }
    }
    uiPos[i].store ((float) pos);
    uiValue[i].store (lastSent[i]);
    uiRunning[i].store (true);
}

void Engine::process (int n, const Transport& tp, const MidiMsg* in, int numIn, std::vector<MidiMsg>& out)
{
    out.clear();
    if (n <= 0) return;

    const double bpm = (tp.hasTempo && tp.bpm > 1.0) ? tp.bpm : std::max (1.0, global.fallbackBpm);
    const double beatsPerSample = bpm / 60.0 / sr;
    const bool hostRunning = tp.playing;
    const bool freeRunning = ! tp.playing && global.runWhenStopped;

    auto evalAll = [&] (int offset)
    {
        for (int l = 0; l < NumLanes; ++l)
        {
            const auto& lane = lanes[(size_t) l];
            if (lane.retrig != Retrig::Off)
            {
                const bool running = noteStart[(size_t) l] >= 0;
                const double beats = running ? (double) (sampleClock + offset - noteStart[(size_t) l]) * beatsPerSample : 0.0;
                evaluate (l, offset, beats, running, false, out);
            }
            else if (hostRunning)
                evaluate (l, offset, tp.ppq + offset * beatsPerSample, true, false, out);
            else
                evaluate (l, offset, freeBeats + offset * beatsPerSample, freeRunning, false, out);
        }
    };

    int cursor = 0;
    auto runTo = [&] (int end)
    {
        while (cursor + tickCountdown < end)
        {
            cursor += tickCountdown;
            evalAll (cursor);
            tickCountdown = TickSamples;
        }
        tickCountdown -= end - cursor;
        cursor = end;
    };

    for (int e = 0; e < numIn; ++e)
    {
        MidiMsg m = in[e];
        m.offset = std::clamp (m.offset, 0, n - 1);
        runTo (std::max (cursor, m.offset));

        const int type = m.status & 0xF0;
        const int channel = (m.status & 0x0F) + 1;
        bool pass = true;

        if (type == 0xB0 && m.size >= 3)
        {
            const int armed = learnLane.load();
            if (armed >= 0 && armed < NumLanes && m.d1 < 120)
            {
                learnedCC.store (m.d1);
                learnedChannel.store (channel);
                learnedLane.store (armed);
                learnLane.store (-1);
                lanes[(size_t) armed].cc = m.d1;        // take effect now; the wrapper syncs its parameter
                lanes[(size_t) armed].channel = channel;
                pass = false;
            }
            else if (global.blockInputCC && laneUsesCC (channel, m.d1))
                pass = false;
        }
        else if (type == 0xC0 && global.pcRecall && m.d1 < NumSnapshots)
        {
            pendingRecall.store (m.d1);
            pass = false;
        }

        if (pass) out.push_back (m);

        if (type == 0x90 && m.d2 > 0)
        {
            for (int l = 0; l < NumLanes; ++l)
                if (lanes[(size_t) l].retrig != Retrig::Off)
                {
                    noteStart[(size_t) l] = sampleClock + m.offset;
                    evaluate (l, m.offset, 0.0, true, true, out);
                }
        }
    }
    runTo (n);

    freeBeats = hostRunning ? tp.ppq + n * beatsPerSample : freeBeats + n * beatsPerSample;
    sampleClock += n;

    std::stable_sort (out.begin(), out.end(), [] (const MidiMsg& a, const MidiMsg& b) { return a.offset < b.offset; });
}
} // namespace ccp
