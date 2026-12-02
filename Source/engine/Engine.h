// CC Painter engine: four tempo-synced MIDI CC lanes. Plain C++ (no JUCE) so it can be tested.
//
// Each lane turns a position in musical time into a 0..1 value (drawn curve, steps or seeded
// random), smooths it, scales it by depth, the Build macro and a min/max range, and sends a
// 7-bit CC on its own channel whenever the value changes. Lanes run from the host's song
// position, from a free-running clock while the host is stopped, or from the last note-on
// (Retrigger), which gives per-note filter envelopes to hardware that has none.
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace ccp
{
constexpr int NumLanes = 4;
constexpr int DrawPoints = 128;   // drawn curve resolution (inclusive end points)
constexpr int MaxSteps = 32;
constexpr int NumLengths = 10;
constexpr int NumSnapshots = 4;

enum class Mode { Draw = 0, Steps, Random };
enum class Retrig { Off = 0, Loop, OneShot };

// Lane length choices: 1/16, 1/8, 1/4, 1/2, 1 bar, 2, 4, 8, 16 and 32 bars (4/4).
double lengthInBeats (int index);
const char* lengthName (int index);

struct LaneSettings
{
    bool on = true;
    int cc = 74;             // 0..127
    int channel = 1;         // 1..16
    Mode mode = Mode::Draw;
    int length = 4;          // index into the length table (1 bar)
    float phase = 0.0f;      // 0..1 of a cycle
    float smooth = 0.0f;     // 0..1 (0 = none, 1 = about a second of lag)
    float depth = 1.0f;      // 0..1
    int lo = 0, hi = 127;    // output range; lo > hi inverts the lane
    Retrig retrig = Retrig::Off;
    int steps = 16;          // 1..32, used by Steps and Random
    bool followBuild = true; // depth is scaled by the Build macro
};

struct GlobalSettings
{
    float build = 1.0f;          // 0..1 macro that scales every following lane's depth
    bool runWhenStopped = true;  // keep sweeping (at the host / fallback tempo) when the host is stopped
    bool hardwareRate = false;   // at most one message per lane every 4 ms (safe for 5-pin DIN)
    bool blockInputCC = true;    // drop incoming CCs that a lane is already painting
    bool pcRecall = true;        // program change 1..4 on the input recalls snapshot 1..4
    double fallbackBpm = 120.0;  // used when the host gives no tempo (standalone)
};

struct LaneShape
{
    std::array<float, DrawPoints> draw {};
    std::array<float, MaxSteps> steps {};
    uint32_t seed = 1;
};

struct Transport
{
    bool hasTempo = false;
    bool playing = false;
    double bpm = 120.0;
    double ppq = 0.0;   // song position in quarter notes at the start of the block
};

struct MidiMsg
{
    int offset = 0;
    uint8_t status = 0, d1 = 0, d2 = 0;
    int size = 3;   // 1, 2 or 3 bytes
};

// ---- pure helpers (tested directly) ----
float drawValue (const LaneShape&, double pos);                  // linear interpolation, pos in 0..1
float randomValue (uint32_t seed, int64_t cycle, int step);      // deterministic 0..1
float shapeValue (const LaneSettings&, const LaneShape&, double pos, int64_t cycle);
int scaleToCC (float v, float depth, int lo, int hi);

// Shape generators for the "Shape" menu and presets.
enum class ShapeKind { RampUp = 0, RampDown, Triangle, Sine, Square, ExpRise, ExpFall, Wobble, Flat, NumKinds };
const char* shapeName (ShapeKind);
void fillDraw (LaneShape&, ShapeKind);
enum class StepKind { Ladder = 0, Alternate, Accent, RandomFill, NumKinds };
const char* stepKindName (StepKind);
void fillSteps (LaneShape&, StepKind, uint32_t seed = 1);

// Compact text form of a lane shape (draw points, step values, seed) for session state and presets.
std::string encodeShape (const LaneShape&);
bool decodeShape (const std::string&, LaneShape&);

class Engine
{
public:
    static constexpr int TickSamples = 32;   // control resolution (0.7 ms at 48 kHz)

    void prepare (double sampleRate);
    void reset();

    void setLane (int lane, const LaneSettings& s) { lanes[(size_t) lane] = s; }
    const LaneSettings& getLane (int lane) const { return lanes[(size_t) lane]; }
    void setShape (int lane, const LaneShape& s) { shapes[(size_t) lane] = s; }
    const LaneShape& getShape (int lane) const { return shapes[(size_t) lane]; }
    void setGlobal (const GlobalSettings& g) { global = g; }

    // Input MIDI (sorted by offset) goes through, minus blocked CCs and consumed program changes;
    // the painted CCs are merged in. `out` is cleared first and comes back sorted by offset.
    void process (int numSamples, const Transport&, const MidiMsg* in, int numIn, std::vector<MidiMsg>& out);

    // MIDI learn: the next CC that arrives on the input sets this lane's CC number and channel.
    void armLearn (int lane) { learnLane.store (lane); }
    int armedLane() const { return learnLane.load(); }
    // Returns true once per learned CC and fills lane / cc / channel.
    bool takeLearned (int& lane, int& cc, int& channel);
    // Program change recall: -1 when none is pending.
    int takeRecall() { return pendingRecall.exchange (-1); }

    // UI feedback, safe to read from another thread.
    float lanePosition (int lane) const { return uiPos[(size_t) lane].load(); }
    int laneValue (int lane) const { return uiValue[(size_t) lane].load(); }
    bool laneRunning (int lane) const { return uiRunning[(size_t) lane].load(); }

private:
    void evaluate (int lane, int offset, double beats, bool running, bool snap, std::vector<MidiMsg>& out);
    bool laneUsesCC (int channel, int cc) const;

    double sr = 48000.0;
    std::array<LaneSettings, NumLanes> lanes {};
    std::array<LaneShape, NumLanes> shapes {};
    GlobalSettings global;

    int64_t sampleClock = 0;           // absolute sample counter
    double freeBeats = 0.0;            // free-running clock while the host is stopped
    int tickCountdown = 0;
    std::array<int64_t, NumLanes> noteStart {};   // sample of the last note-on (-1 = none yet)
    std::array<float, NumLanes> smoothed {};
    std::array<bool, NumLanes> haveSmoothed {};
    std::array<int, NumLanes> lastSent {};
    std::array<int64_t, NumLanes> lastSentAt {};
    std::array<int, NumLanes> lastChannel {}, lastCC {};

    std::atomic<int> learnLane { -1 };
    std::atomic<int> learnedLane { -1 }, learnedCC { 0 }, learnedChannel { 1 };
    std::atomic<int> pendingRecall { -1 };
    std::array<std::atomic<float>, NumLanes> uiPos {};
    std::array<std::atomic<int>, NumLanes> uiValue {};
    std::array<std::atomic<bool>, NumLanes> uiRunning {};
};
} // namespace ccp
