#pragma once

#include "../keyboard/Device.hpp"

namespace ambient {

enum class ProgressMode { Always, FollowGame, Off };
enum class ProgressColor { Pastel, Player };

struct Options {
    bool enabled = true;
    std::string device = "k500";
    SceneOptions scenes;
    bool garageGlow = true;
    bool loadingKeys = true;
    bool playFlash = true;
    ProgressMode progress = ProgressMode::Always;
    ProgressColor progressColor = ProgressColor::Pastel;
    float celebrateSeconds = 2.5f;
    std::string darkMode = "white";
};

Options readOptions();

}
