// Engine tests: length table, shape generators, scaling (depth, Build, inverted ranges),
// a ramp lane sweeping across a bar in order, messages only on change, channel and CC in the
// status bytes, phase offset, steps and seeded random (repeatable on replay), smoothing,
// note retrigger (loop and one-shot), stopped transport (free run on and off), the hardware
// rate limit, input pass-through and blocking, MIDI learn, program-change snapshot recall,
// sorted sample-accurate output, block-size independence, shape state round trip, every
// preset valid, and CPU headroom.
#include "Engine.h"
#include "Presets.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <vector>

using namespace ccp;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("FAIL %s:%d: ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

struct Out { int64_t t; uint8_t status, d1, d2; };
struct In { int64_t t; uint8_t status, d1, d2; };

struct Run
{
    double fs = 48000.0, bpm = 120.0, startPpq = 0.0;
    bool playing = true, hasTempo = true;
    int block = 256;
};

// Renders `samples` samples, feeding timed input, and returns every output message with its absolute time.
static std::vector<Out> render (Engine& e, int64_t samples, const Run& r, const std::vector<In>& input = {})
{
    std::vector<Out> result;
    std::vector<MidiMsg> in, out;
    size_t next = 0;
    for (int64_t pos = 0; pos < samples; pos += r.block)
    {
        const int n = (int) std::min<int64_t> (r.block, samples - pos);
        in.clear();
        while (next < input.size() && input[next].t < pos + n)
        {
            MidiMsg m; m.offset = (int) (input[next].t - pos); m.status = input[next].status; m.d1 = input[next].d1; m.d2 = input[next].d2;
            m.size = ((m.status & 0xF0) == 0xC0 || (m.status & 0xF0) == 0xD0) ? 2 : 3;
            in.push_back (m); ++next;
        }
        Transport tp; tp.hasTempo = r.hasTempo; tp.playing = r.playing; tp.bpm = r.bpm;
        tp.ppq = r.startPpq + (double) pos / r.fs * r.bpm / 60.0;
        e.process (n, tp, in.data(), (int) in.size(), out);
        int last = -1;
        for (const auto& m : out)
        {
            CHECK (m.offset >= 0 && m.offset < n, "offset %d inside block of %d", m.offset, n);
            CHECK (m.offset >= last, "output sorted");
            last = m.offset;
            result.push_back ({ pos + m.offset, m.status, m.d1, m.d2 });
        }
    }
    return result;
}

static std::vector<Out> ccOnly (const std::vector<Out>& v, int cc)
{
    std::vector<Out> r;
    for (const auto& m : v) if ((m.status & 0xF0) == 0xB0 && m.d1 == cc) r.push_back (m);
    return r;
}

static Engine& single (Engine& e, const LaneSettings& l, ShapeKind k = ShapeKind::RampUp, double fs = 48000.0)
{
    e.prepare (fs);
    for (int i = 0; i < NumLanes; ++i) { LaneSettings o; o.on = false; o.cc = 100 + i; e.setLane (i, o); }
    e.setLane (0, l);
    LaneShape s; fillDraw (s, k); fillSteps (s, StepKind::Ladder); s.seed = 7;
    e.setShape (0, s);
    e.setGlobal (GlobalSettings());
    return e;
}

int main()
{
    const double fs = 48000.0;
    const int64_t bar = (int64_t) (fs * 2.0);   // one 4/4 bar at 120 bpm

    // ---- lengths
    CHECK (lengthInBeats (0) == 0.25 && lengthInBeats (4) == 4.0 && lengthInBeats (9) == 128.0, "length table 1/16 .. 32 bars");
    CHECK (lengthInBeats (-3) == 0.25 && lengthInBeats (99) == 128.0, "length index clamps");

    // ---- shapes
    {
        LaneShape s;
        for (int k = 0; k < (int) ShapeKind::NumKinds; ++k)
        {
            fillDraw (s, (ShapeKind) k);
            bool inRange = true;
            for (float v : s.draw) inRange = inRange && v >= 0.0f && v <= 1.0f;
            CHECK (inRange, "%s stays in 0..1", shapeName ((ShapeKind) k));
        }
        fillDraw (s, ShapeKind::RampUp);
        CHECK (drawValue (s, 0.0) == 0.0f && std::abs (drawValue (s, 1.0) - 1.0f) < 1e-6f && std::abs (drawValue (s, 0.5) - 0.5f) < 1e-3f, "ramp interpolates");
        fillDraw (s, ShapeKind::ExpFall);
        CHECK (s.draw.front() > 0.99f && s.draw.back() < 0.01f, "exp fall goes 1 -> 0");
        fillDraw (s, ShapeKind::Sine);
        CHECK (s.draw.front() < 0.01f && std::abs (drawValue (s, 0.5) - 1.0f) < 0.01f, "sine starts low, peaks mid-cycle");
    }

    // ---- scaling
    CHECK (scaleToCC (1.0f, 1.0f, 0, 127) == 127 && scaleToCC (0.0f, 1.0f, 0, 127) == 0, "full range");
    CHECK (scaleToCC (1.0f, 0.5f, 0, 127) == 64, "depth halves the sweep");
    CHECK (scaleToCC (1.0f, 0.0f, 30, 100) == 30, "depth 0 sits at min");
    CHECK (scaleToCC (1.0f, 1.0f, 100, 20) == 20 && scaleToCC (0.0f, 1.0f, 100, 20) == 100, "min > max inverts");
    CHECK (scaleToCC (2.0f, 3.0f, -5, 300) == 127, "inputs clamp");

    // ---- a one-bar ramp sweeps 0..127 upward, in order, only on change, on the right channel
    {
        Engine e; LaneSettings l; l.cc = 74; l.channel = 3; l.length = 4;
        single (e, l);
        auto out = render (e, bar - 64, Run());
        auto cc = ccOnly (out, 74);
        CHECK (cc.size() > 100, "ramp sends many values (%d)", (int) cc.size());
        bool rising = true, changes = true, chan = true;
        for (size_t i = 1; i < cc.size(); ++i) { rising = rising && cc[i].d2 >= cc[i - 1].d2; changes = changes && cc[i].d2 != cc[i - 1].d2; }
        for (auto& m : cc) chan = chan && m.status == 0xB2;
        CHECK (rising, "ramp only goes up within the bar");
        CHECK (changes, "no repeated values");
        CHECK (chan, "status byte is CC on channel 3");
        CHECK (! cc.empty() && cc.front().d2 == 0 && cc.back().d2 >= 125, "starts at 0, reaches the top (%d)", cc.empty() ? -1 : cc.back().d2);
        CHECK (out.size() == cc.size(), "nothing else is sent");
        // value half way through the bar is about 64
        int mid = -1; for (auto& m : cc) if (m.t <= bar / 2) mid = m.d2;
        CHECK (std::abs (mid - 64) <= 1, "half way is ~64 (%d)", mid);
    }

    // ---- song position: starting at beat 2 of the bar starts half way up
    {
        Engine e; LaneSettings l; l.length = 4;
        single (e, l);
        Run r; r.startPpq = 2.0;
        auto cc = ccOnly (render (e, 512, r), 74);
        CHECK (! cc.empty() && std::abs (cc.front().d2 - 64) <= 1, "follows host position (%d)", cc.empty() ? -1 : cc.front().d2);
    }

    // ---- phase offset of a quarter cycle
    {
        Engine e; LaneSettings l; l.length = 4; l.phase = 0.25f;
        single (e, l);
        auto cc = ccOnly (render (e, 512, Run()), 74);
        CHECK (! cc.empty() && std::abs (cc.front().d2 - 32) <= 1, "phase shifts the cycle (%d)", cc.empty() ? -1 : cc.front().d2);
    }

    // ---- lane off / depth 0 / Build
    {
        Engine e; LaneSettings l; l.on = false;
        single (e, l);
        CHECK (render (e, bar, Run()).empty(), "lane off sends nothing");

        LaneSettings d; d.lo = 40; d.depth = 0.0f;
        single (e, d);
        auto cc = ccOnly (render (e, bar, Run()), 74);
        CHECK (cc.size() == 1 && cc[0].d2 == 40, "depth 0 sends min once");

        LaneSettings b; b.length = 4;
        single (e, b);
        GlobalSettings g; g.build = 0.5f; e.setGlobal (g);
        int top = 0; for (auto& m : ccOnly (render (e, bar - 64, Run()), 74)) top = std::max (top, (int) m.d2);
        CHECK (top >= 62 && top <= 64, "build 0.5 halves the sweep (%d)", top);

        b.followBuild = false; single (e, b); e.setGlobal (g);
        top = 0; for (auto& m : ccOnly (render (e, bar - 64, Run()), 74)) top = std::max (top, (int) m.d2);
        CHECK (top >= 125, "lane not following Build keeps its depth (%d)", top);
    }

    // ---- steps
    {
        Engine e; LaneSettings l; l.mode = Mode::Steps; l.steps = 4; l.length = 4;
        single (e, l);
        auto cc = ccOnly (render (e, bar - 64, Run()), 74);
        // ladder values for steps 0..3: 0, 1/15, 2/15, 3/15 of 127
        CHECK (cc.size() == 4, "4 steps -> 4 messages (%d)", (int) cc.size());
        if (cc.size() == 4)
        {
            CHECK (cc[1].t == bar / 4 && cc[2].t == bar / 2, "steps land on the beat (%lld, %lld)", (long long) cc[1].t, (long long) cc[2].t);
            CHECK (cc[3].d2 == scaleToCC (3.0f / 15.0f, 1.0f, 0, 127), "step value");
        }
    }

    // ---- random: repeatable for the same song position and seed, different with a new seed
    {
        LaneSettings l; l.mode = Mode::Random; l.steps = 16; l.length = 4;
        Engine a, b, c;
        single (a, l); single (b, l); single (c, l);
        LaneShape s = c.getShape (0); s.seed = 8; c.setShape (0, s);
        Run r1; r1.block = 256; Run r2; r2.block = 97;
        auto x = ccOnly (render (a, bar * 2, r1), 74), y = ccOnly (render (b, bar * 2, r2), 74), z = ccOnly (render (c, bar * 2, r1), 74);
        bool same = x.size() == y.size();
        for (size_t i = 0; same && i < x.size(); ++i) same = x[i].t == y[i].t && x[i].d2 == y[i].d2;
        CHECK (same, "random is the same on replay, any block size");
        bool differs = x.size() != z.size();
        for (size_t i = 0; ! differs && i < x.size(); ++i) differs = x[i].d2 != z[i].d2;
        CHECK (differs, "a new seed gives a new pattern");
        // bar 2 differs from bar 1 (cycle feeds the hash)
        std::vector<int> bar1, bar2;
        for (auto& m : x) (m.t < bar ? bar1 : bar2).push_back (m.d2);
        CHECK (bar1 != bar2, "each cycle gets fresh values");
        std::map<int, int> hist; int lo = 127, hi = 0;
        for (int i = 0; i < 4000; ++i) { float v = randomValue (5, i / 16, i % 16); hist[(int) (v * 4)]++; lo = std::min (lo, (int) (v * 127)); hi = std::max (hi, (int) (v * 127)); }
        CHECK (hist[0] > 800 && hist[1] > 800 && hist[2] > 800 && hist[3] > 800, "random spreads evenly");
        CHECK (lo < 3 && hi > 124, "random covers the range");
    }

    // ---- smoothing turns a square into a glide
    {
        Engine a, b; LaneSettings l; l.length = 4;
        single (a, l, ShapeKind::Square);
        l.smooth = 0.3f; single (b, l, ShapeKind::Square);
        auto hard = ccOnly (render (a, bar, Run()), 74), soft = ccOnly (render (b, bar, Run()), 74);
        int64_t hardEnd = 0; for (auto& m : hard) if (m.d2 == 0 && hardEnd == 0) hardEnd = m.t;
        CHECK (hardEnd > 0 && hardEnd - bar / 2 < bar / 100, "unsmoothed square drops within 1%% of the bar");
        CHECK (soft.size() > 30, "smoothed square glides (%d)", (int) soft.size());
        int at = -1; for (auto& m : soft) if (m.t <= bar / 2 + (int64_t) (0.03 * fs)) at = m.d2;
        CHECK (at > 70 && at < 127, "30 ms after the drop it is still on its way down (%d)", at);
    }

    // ---- retrigger loop: restarts at each note, nothing before the first note
    {
        Engine e; LaneSettings l; l.length = 4; l.retrig = Retrig::Loop;
        single (e, l);
        const int64_t n1 = 10000, n2 = 30000;
        auto out = render (e, 40000, Run(), { { n1, 0x90, 60, 100 }, { n1 + 500, 0x80, 60, 0 }, { n2, 0x90, 62, 100 } });
        auto cc = ccOnly (out, 74);
        CHECK (! cc.empty() && cc.front().t == n1 && cc.front().d2 == 0, "first CC lands on the note at 0");
        int before = 0; for (auto& m : cc) if (m.t < n1) ++before;
        CHECK (before == 0, "silent before the first note");
        bool restart = false; for (auto& m : cc) if (m.t == n2 && m.d2 == 0) restart = true;
        CHECK (restart, "second note restarts at the same sample");
        int notes = 0; for (auto& m : out) if ((m.status & 0xF0) == 0x90 || (m.status & 0xF0) == 0x80) ++notes;
        CHECK (notes == 3, "notes pass through (%d)", notes);
        bool order = true;
        for (size_t i = 0; i < out.size(); ++i) if (out[i].t == n2 && (out[i].status & 0xF0) == 0xB0) order = i > 0 && out[i - 1].t == n2;
        CHECK (order, "note-on is sent before its CC reset");
    }

    // ---- retrigger one-shot: per-note envelope that holds its end value
    {
        Engine e; LaneSettings l; l.length = 2; l.retrig = Retrig::OneShot; l.lo = 20; l.hi = 120;   // 1/4 note
        single (e, l, ShapeKind::ExpFall);
        Run r; r.playing = false;   // works with the host stopped
        GlobalSettings g; g.runWhenStopped = false; e.setGlobal (g);
        auto cc = ccOnly (render (e, bar, r, { { 1000, 0x90, 48, 110 } }), 74);
        CHECK (! cc.empty() && cc.front().d2 == 120, "envelope starts at max");
        CHECK (! cc.empty() && cc.back().d2 == 20, "and ends at min");
        CHECK (! cc.empty() && cc.back().t < 1000 + (int64_t) (fs * 0.5) + 64, "and stops moving after a quarter note");
    }

    // ---- stopped host: free-run on (default) and off
    {
        Engine a; LaneSettings l; l.length = 4;
        single (a, l);
        Run r; r.playing = false; r.hasTempo = false;
        auto cc = ccOnly (render (a, bar, r), 74);
        CHECK (cc.size() > 100, "free runs at the fallback tempo when stopped");
        Engine b; single (b, l);
        GlobalSettings g; g.runWhenStopped = false; b.setGlobal (g);
        CHECK (render (b, bar, r).empty(), "stays quiet when free run is off");
        // fallback tempo of 60 bpm: a bar takes 4 s, so after 2 s it is half way
        Engine c; single (c, l);
        GlobalSettings g2; g2.fallbackBpm = 60.0; c.setGlobal (g2);
        int last = 0; for (auto& m : ccOnly (render (c, (int64_t) (fs * 2), r), 74)) last = m.d2;
        CHECK (std::abs (last - 64) <= 1, "fallback tempo sets the speed (%d)", last);
    }

    // ---- hardware rate limit: no two messages of a lane closer than 4 ms
    {
        Engine e; LaneSettings l; l.length = 0;   // 1/16 ramp: very fast
        single (e, l);
        GlobalSettings g; g.hardwareRate = true; e.setGlobal (g);
        auto cc = ccOnly (render (e, bar, Run()), 74);
        int64_t minGap = INT64_MAX;
        for (size_t i = 1; i < cc.size(); ++i) minGap = std::min (minGap, cc[i].t - cc[i - 1].t);
        CHECK (minGap >= (int64_t) (0.004 * fs), "4 ms minimum gap (%lld)", (long long) minGap);
        Engine f; single (f, l);
        auto fast = ccOnly (render (f, bar, Run()), 74);
        CHECK (fast.size() > cc.size() * 2, "plugin rate sends more (%d vs %d)", (int) fast.size(), (int) cc.size());
    }

    // ---- input: block the painted CC, pass the rest
    {
        Engine e; LaneSettings l; l.channel = 1; l.cc = 74; l.depth = 0.0f;
        single (e, l);
        auto out = render (e, 1024, Run(), { { 10, 0xB0, 74, 99 }, { 20, 0xB0, 71, 55 }, { 30, 0xB1, 74, 33 }, { 40, 0xE0, 0, 64 } });
        bool blocked = true, passed71 = false, passedCh2 = false, bend = false;
        for (auto& m : out)
        {
            if (m.status == 0xB0 && m.d1 == 74 && m.d2 == 99) blocked = false;
            if (m.status == 0xB0 && m.d1 == 71) passed71 = true;
            if (m.status == 0xB1 && m.d1 == 74) passedCh2 = true;
            if (m.status == 0xE0) bend = true;
        }
        CHECK (blocked, "incoming CC 74 on the lane's channel is blocked");
        CHECK (passed71 && passedCh2 && bend, "other CCs, channels and pitch bend pass");
        GlobalSettings g; g.blockInputCC = false; e.setGlobal (g);
        bool through = false;
        for (auto& m : render (e, 256, Run(), { { 5, 0xB0, 74, 99 } })) if (m.d1 == 74 && m.d2 == 99) through = true;
        CHECK (through, "blocking can be turned off");
    }

    // ---- MIDI learn
    {
        Engine e; LaneSettings l; l.cc = 74; l.depth = 0.0f;
        single (e, l);
        int lane, cc, ch;
        CHECK (! e.takeLearned (lane, cc, ch), "nothing learned yet");
        e.armLearn (0);
        auto out = render (e, 512, Run(), { { 100, 0xB4, 19, 64 } });
        CHECK (e.takeLearned (lane, cc, ch) && lane == 0 && cc == 19 && ch == 5, "learns CC 19 on channel 5");
        CHECK (e.armedLane() == -1, "learn disarms");
        bool sent = false; for (auto& m : out) if (m.status == 0xB4 && m.d1 == 19 && m.d2 == 0) sent = true;
        CHECK (sent, "the lane switches to the learned CC straight away");
        bool echoed = false; for (auto& m : out) if (m.d1 == 19 && m.d2 == 64) echoed = true;
        CHECK (! echoed, "the learn message is swallowed");
    }

    // ---- program change recall
    {
        Engine e; LaneSettings l; l.depth = 0.0f;
        single (e, l);
        CHECK (e.takeRecall() == -1, "no recall pending");
        auto out = render (e, 512, Run(), { { 50, 0xC0, 2, 0 }, { 60, 0xC0, 9, 0 } });
        CHECK (e.takeRecall() == 2, "PC 3 recalls snapshot 3");
        int pcs = 0; for (auto& m : out) if ((m.status & 0xF0) == 0xC0) { ++pcs; CHECK (m.d1 == 9, "only out-of-range PC passes"); }
        CHECK (pcs == 1, "consumed PC is not forwarded");
    }

    // ---- block-size independence of the painted CCs
    {
        LaneSettings l; l.length = 3; l.smooth = 0.2f;
        Engine a, b; single (a, l, ShapeKind::Wobble); single (b, l, ShapeKind::Wobble);
        Run r1; r1.block = 512; Run r2; r2.block = 33;
        auto x = ccOnly (render (a, bar * 2, r1), 74), y = ccOnly (render (b, bar * 2, r2), 74);
        bool same = x.size() == y.size();
        for (size_t i = 0; same && i < x.size(); ++i) same = x[i].t == y[i].t && x[i].d2 == y[i].d2;
        CHECK (same, "same output at block 512 and 33 (%d vs %d)", (int) x.size(), (int) y.size());
    }

    // ---- shape state round trip
    {
        LaneShape s; fillDraw (s, ShapeKind::Wobble); fillSteps (s, StepKind::RandomFill, 42); s.seed = 123456;
        LaneShape t;
        CHECK (decodeShape (encodeShape (s), t), "decodes");
        float err = 0; for (int i = 0; i < DrawPoints; ++i) err = std::max (err, std::abs (s.draw[(size_t) i] - t.draw[(size_t) i]));
        for (int i = 0; i < MaxSteps; ++i) err = std::max (err, std::abs (s.steps[(size_t) i] - t.steps[(size_t) i]));
        CHECK (err <= 0.0005f && t.seed == 123456u, "round trip keeps values (err %g)", err);
        LaneShape u = t;
        CHECK (! decodeShape ("garbage", u) && ! decodeShape ("v1;d=1,2", u), "rejects bad text");
        CHECK (u.seed == t.seed, "a failed decode leaves the shape alone");
    }

    // ---- presets
    {
        const auto& ps = factoryPresets();
        CHECK (ps.size() >= 8, "at least 8 factory presets (%d)", (int) ps.size());
        for (const auto& p : ps)
        {
            bool ok = p.build >= 0 && p.build <= 1;
            int active = 0;
            for (int i = 0; i < NumLanes; ++i)
            {
                const auto& l = p.lanes[(size_t) i];
                ok = ok && l.cc >= 0 && l.cc < 128 && l.channel >= 1 && l.channel <= 16 && l.length >= 0 && l.length < NumLengths
                        && l.lo >= 0 && l.lo < 128 && l.hi >= 0 && l.hi < 128 && l.steps >= 1 && l.steps <= MaxSteps;
                active += l.on ? 1 : 0;
            }
            CHECK (ok && active > 0, "preset %s valid", p.name);
            Engine e; e.prepare (fs);
            for (int i = 0; i < NumLanes; ++i) { e.setLane (i, p.lanes[(size_t) i]); e.setShape (i, p.shapes[(size_t) i]); }
            auto out = render (e, bar * 2, Run(), { { 100, 0x90, 48, 100 }, { 24000, 0x90, 50, 100 } });
            int ccs = 0; for (auto& m : out) if ((m.status & 0xF0) == 0xB0) ++ccs;
            CHECK (ccs > 2, "preset %s paints (%d CCs)", p.name, ccs);
        }
    }

    // ---- CPU: 4 lanes over 10 minutes of audio must be trivially cheap
    {
        Engine e; e.prepare (fs);
        for (int i = 0; i < NumLanes; ++i) { LaneSettings l; l.cc = 70 + i; l.length = i; l.smooth = 0.2f; l.mode = (Mode) (i % 3); e.setLane (i, l); LaneShape s; fillDraw (s, ShapeKind::Wobble); e.setShape (i, s); }
        std::vector<MidiMsg> out; out.reserve (4096);
        const auto t0 = std::chrono::steady_clock::now();
        Transport tp; tp.hasTempo = true; tp.playing = true; tp.bpm = 174.0;
        const int64_t total = (int64_t) (fs * 600);
        for (int64_t pos = 0; pos < total; pos += 512) { tp.ppq = (double) pos / fs * 174.0 / 60.0; e.process (512, tp, nullptr, 0, out); }
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("cpu: 600 s processed in %.3f s (%.0fx real time)\n", secs, 600.0 / secs);
        CHECK (600.0 / secs > 200.0, "at least 200x real time (%.1fx)", 600.0 / secs);
    }

    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
