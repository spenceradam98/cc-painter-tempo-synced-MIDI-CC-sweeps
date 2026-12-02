// Factory presets: a whole painter (four lanes, their shapes and the Build macro).
#pragma once

#include "Engine.h"

namespace ccp
{
struct Preset
{
    const char* name = "";
    float build = 1.0f;
    std::array<LaneSettings, NumLanes> lanes {};
    std::array<LaneShape, NumLanes> shapes {};
};

const std::vector<Preset>& factoryPresets();
Preset initPreset();
} // namespace ccp
