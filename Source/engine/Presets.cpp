#include "Presets.h"

namespace ccp
{
namespace
{
LaneSettings lane (int cc, Mode mode, int length, int lo, int hi)
{
    LaneSettings l;
    l.cc = cc; l.mode = mode; l.length = length; l.lo = lo; l.hi = hi;
    return l;
}
LaneSettings off (int cc)
{
    LaneSettings l;
    l.on = false; l.cc = cc;
    return l;
}
LaneShape draw (ShapeKind k, StepKind sk = StepKind::Accent, uint32_t seed = 1)
{
    LaneShape s;
    fillDraw (s, k);
    fillSteps (s, sk, seed);
    s.seed = seed;
    return s;
}
// Length indices: 0 1/16, 1 1/8, 2 1/4, 3 1/2, 4 1 bar, 5 2 bars, 6 4 bars, 7 8 bars, 8 16 bars, 9 32 bars
} // namespace

Preset initPreset()
{
    Preset p;
    p.name = "Init";
    p.lanes = { lane (74, Mode::Draw, 4, 0, 127), off (71), off (10), off (1) };
    p.shapes = { draw (ShapeKind::RampUp), draw (ShapeKind::Triangle), draw (ShapeKind::Sine), draw (ShapeKind::RampDown) };
    return p;
}

const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> list = []
    {
        std::vector<Preset> v;
        v.push_back (initPreset());

        {   // 8-bar build: cutoff opens on an exponential curve, resonance creeps up, pan breathes
            Preset p; p.name = "Rave Riser 8";
            p.lanes[0] = lane (74, Mode::Draw, 7, 20, 127);
            p.lanes[1] = lane (71, Mode::Draw, 7, 10, 90); p.lanes[1].depth = 0.75f;
            p.lanes[2] = lane (10, Mode::Draw, 4, 40, 88); p.lanes[2].followBuild = false;
            p.lanes[3] = off (1);
            p.shapes = { draw (ShapeKind::ExpRise), draw (ShapeKind::RampUp), draw (ShapeKind::Sine), draw (ShapeKind::Flat) };
            v.push_back (p);
        }
        {   // half-bar filter wobble with a slower resonance swing, for hoover and reese patches
            Preset p; p.name = "Hoover Wobble";
            p.lanes[0] = lane (74, Mode::Draw, 3, 30, 110);
            p.lanes[1] = lane (71, Mode::Draw, 4, 40, 100);
            p.lanes[2] = lane (1, Mode::Draw, 5, 0, 127); p.lanes[2].depth = 0.5f;
            p.lanes[3] = off (10);
            p.shapes = { draw (ShapeKind::Wobble), draw (ShapeKind::Triangle), draw (ShapeKind::Sine), draw (ShapeKind::Flat) };
            v.push_back (p);
        }
        {   // stepped cutoff accents and resonance flicks for squelchy acid lines
            Preset p; p.name = "Acid Steps";
            p.lanes[0] = lane (74, Mode::Steps, 4, 25, 118); p.lanes[0].smooth = 0.15f;
            p.lanes[1] = lane (71, Mode::Steps, 3, 50, 115); p.lanes[1].steps = 8;
            p.lanes[2] = off (10); p.lanes[3] = off (1);
            p.shapes = { draw (ShapeKind::RampUp, StepKind::Accent), draw (ShapeKind::RampUp, StepKind::Alternate), draw (ShapeKind::Sine), draw (ShapeKind::Flat) };
            v.push_back (p);
        }
        {   // a filter envelope fired by every note, for hardware synths that have none
            Preset p; p.name = "Pluck Envelope";
            p.lanes[0] = lane (74, Mode::Draw, 2, 25, 120); p.lanes[0].retrig = Retrig::OneShot;
            p.lanes[1] = lane (71, Mode::Draw, 1, 30, 80);  p.lanes[1].retrig = Retrig::OneShot;
            p.lanes[2] = off (10); p.lanes[3] = off (1);
            p.shapes = { draw (ShapeKind::ExpFall), draw (ShapeKind::ExpFall), draw (ShapeKind::Sine), draw (ShapeKind::Flat) };
            v.push_back (p);
        }
        {   // drifting random cutoff and pan, smoothed so it wanders like a weak signal
            Preset p; p.name = "Pirate Random";
            p.lanes[0] = lane (74, Mode::Random, 4, 30, 100); p.lanes[0].smooth = 0.3f;
            p.lanes[1] = lane (10, Mode::Random, 5, 30, 98);  p.lanes[1].smooth = 0.6f; p.lanes[1].steps = 4; p.lanes[1].followBuild = false;
            p.lanes[2] = off (71); p.lanes[3] = off (1);
            p.shapes = { draw (ShapeKind::Flat, StepKind::Accent, 303), draw (ShapeKind::Flat, StepKind::Accent, 909), draw (ShapeKind::Sine), draw (ShapeKind::Flat) };
            v.push_back (p);
        }
        {   // slow pan, filter and send moves for a dub mix
            Preset p; p.name = "Dub Pan Drift";
            p.lanes[0] = lane (10, Mode::Draw, 6, 20, 108); p.lanes[0].followBuild = false;
            p.lanes[1] = lane (74, Mode::Draw, 7, 40, 90);  p.lanes[1].phase = 0.25f;
            p.lanes[2] = lane (91, Mode::Draw, 5, 0, 70);
            p.lanes[3] = off (1);
            p.shapes = { draw (ShapeKind::Sine), draw (ShapeKind::Sine), draw (ShapeKind::Triangle), draw (ShapeKind::Flat) };
            v.push_back (p);
        }
        {   // eighth-note expression chop with a two-bar stepped cutoff climb, robot-funk style
            Preset p; p.name = "Electro Gate";
            p.lanes[0] = lane (11, Mode::Draw, 1, 30, 120); p.lanes[0].smooth = 0.05f; p.lanes[0].followBuild = false;
            p.lanes[1] = lane (74, Mode::Steps, 5, 35, 115);
            p.lanes[2] = off (71); p.lanes[3] = off (1);
            p.shapes = { draw (ShapeKind::Square), draw (ShapeKind::RampUp, StepKind::Ladder), draw (ShapeKind::Sine), draw (ShapeKind::Flat) };
            v.push_back (p);
        }
        {   // a 2-step filter skip: open on the off-beats, gentle swing on resonance
            Preset p; p.name = "Garage Skip";
            p.lanes[0] = lane (74, Mode::Steps, 4, 45, 105); p.lanes[0].steps = 8; p.lanes[0].smooth = 0.1f;
            p.lanes[1] = lane (71, Mode::Draw, 5, 20, 70);
            p.lanes[2] = off (10); p.lanes[3] = off (1);
            p.shapes = { draw (ShapeKind::RampUp, StepKind::Alternate), draw (ShapeKind::Sine), draw (ShapeKind::Sine), draw (ShapeKind::Flat) };
            p.shapes[0].steps = { 0.2f, 0.85f, 0.3f, 0.9f, 0.2f, 0.75f, 0.45f, 1.0f };
            v.push_back (p);
        }
        return v;
    }();
    return list;
}
} // namespace ccp
