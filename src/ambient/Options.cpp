#include "Options.hpp"

#include <Geode/Geode.hpp>
#include <Geode/utils/string.hpp>
#include <windows.h>

using namespace geode::prelude;

namespace ambient {

namespace {

std::string gamePath() {
    std::wstring buffer(MAX_PATH, L'\0');
    auto length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    buffer.resize(length);
    return utils::string::wideToUtf8(buffer);
}

Rgb rgb(ccColor3B c) {
    return {c.r, c.g, c.b};
}

}

Options readOptions() {
    auto mod = Mod::get();
    Options o;
    o.enabled = mod->getSettingValue<bool>("enabled");
    o.scenes.gamePath = gamePath();
    o.scenes.menuFps = static_cast<int>(mod->getSettingValue<int64_t>("menu-fps"));
    o.scenes.levelSmoothing = static_cast<int>(mod->getSettingValue<int64_t>("level-smoothing"));
    o.scenes.levelFps = static_cast<int>(mod->getSettingValue<int64_t>("level-fps"));
    o.scenes.audio = mod->getSettingValue<bool>("audio-bars");
    o.scenes.audioGain = static_cast<float>(mod->getSettingValue<double>("audio-gain"));
    o.scenes.audioStyle = mod->getSettingValue<std::string>("audio-style");
    o.scenes.vivid = static_cast<float>(mod->getSettingValue<double>("color-purity"));
    o.scenes.audioOrientation = mod->getSettingValue<std::string>("audio-orientation");
    auto mode = mod->getSettingValue<std::string>("capture-mode");
    o.scenes.captureEngine = mode == "zones" ? "screen_zones" : mode == "ambient" ? "screen_dominant" : "screen";
    o.scenes.rgbAuto = mod->getSettingValue<bool>("auto-rgb");
    o.scenes.rgbHoldMs = static_cast<int>(mod->getSettingValue<double>("auto-rgb-hold") * 1000.0);
    o.scenes.rgbFadeInMs = static_cast<int>(mod->getSettingValue<double>("auto-rgb-fade-in") * 1000.0);
    o.scenes.rgbFadeOutMs = static_cast<int>(mod->getSettingValue<double>("auto-rgb-fade-out") * 1000.0);
    o.darkMode = mod->getSettingValue<std::string>("dark-fallback");
    o.scenes.darkRatio = o.darkMode == "off" ? 0.f : static_cast<float>(mod->getSettingValue<double>("dark-threshold"));
    o.scenes.darkEngine = o.darkMode == "rgb" ? mod->getSettingValue<std::string>("dark-effect") : o.darkMode == "auto" ? "auto" : "";
    o.scenes.darkHoldMs = static_cast<int>(mod->getSettingValue<double>("dark-hold") * 1000.0);
    o.scenes.darkFadeInMs = static_cast<int>(mod->getSettingValue<double>("dark-fade-in") * 1000.0);
    o.scenes.darkFadeOutMs = static_cast<int>(mod->getSettingValue<double>("dark-fade-out") * 1000.0);
    o.scenes.darkAudioGain = static_cast<float>(mod->getSettingValue<double>("dark-audio-gain"));
    o.scenes.darkAudioStyle = mod->getSettingValue<std::string>("dark-audio-style");
    o.scenes.darkAudioOrientation = mod->getSettingValue<std::string>("dark-audio-orientation");
    o.scenes.musicReactive = mod->getSettingValue<bool>("music-reactive");
    o.scenes.darkColor = Rgb {255, 255, 255};
    o.scenes.minBrightness = static_cast<float>(mod->getSettingValue<double>("min-brightness"));
    o.scenes.practiceColor = rgb(mod->getSettingValue<ccColor3B>("practice-color"));
    o.scenes.completeColor = rgb(mod->getSettingValue<ccColor3B>("complete-color"));
    o.garageGlow = mod->getSettingValue<bool>("garage-glow");
    o.loadingKeys = mod->getSettingValue<bool>("loading-keys");
    o.playFlash = mod->getSettingValue<bool>("play-flash");
    auto progress = mod->getSettingValue<std::string>("progress-keys");
    o.progress = progress == "off" ? ProgressMode::Off : progress == "follow-game" ? ProgressMode::FollowGame : ProgressMode::Always;
    o.progressColor = mod->getSettingValue<std::string>("progress-color") == "player" ? ProgressColor::Player : ProgressColor::Pastel;
    o.celebrateSeconds = static_cast<float>(mod->getSettingValue<double>("celebrate-seconds"));
    return o;
}

}
