#pragma once

#include <cstdint>
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ambient {

struct Rgb {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;

    bool operator==(Rgb const&) const = default;
};

enum class Key {
    Esc, F1, F2, F3, F4, F5, F6, F7, F8,
    W, A, S, D, Up, Down, Left, Right, Space,
};

enum class Scene {
    Ambient,
    Level,
    LevelReactive,
    Celebrate,
    Practice,
    Complete,
};

struct KeyPoint {
    float x = 0.f;
    float y = 0.f;
};

struct SceneOptions {
    std::string gamePath;
    int menuFps = 15;
    int levelFps = 60;
    int levelSmoothing = 45;
    bool audio = true;
    float audioGain = 2.5f;
    std::string audioStyle = "equalizer";
    std::string audioOrientation = "vertical";
    std::string captureEngine = "screen";
    bool rgbAuto = true;
    int rgbHoldMs = 1500;
    int rgbFadeInMs = 600;
    int rgbFadeOutMs = 300;
    float darkRatio = 0.75f;
    std::optional<Rgb> darkColor = Rgb {255, 255, 255};
    std::string darkEngine = "auto";
    int darkHoldMs = 1750;
    int darkFadeInMs = 500;
    int darkFadeOutMs = 250;
    float darkAudioGain = 0.55f;
    std::string darkAudioStyle = "equalizer";
    std::string darkAudioOrientation = "horizontal";
    bool musicReactive = true;
    float minBrightness = 0.15f;
    float vivid = 0.85f;
    Rgb practiceColor {0, 90, 255};
    Rgb completeColor {60, 255, 110};

    bool operator==(SceneOptions const&) const = default;
};

using Overlay = std::vector<std::optional<Rgb>>;

struct AudioFrame {
    std::array<float, 16> bands {};
    float level = 0.f;
    bool valid = false;
};

class Device {
public:
    virtual ~Device() = default;

    virtual std::string_view name() const = 0;
    virtual void start() = 0;
    virtual void stop() = 0;
    virtual bool ready() const = 0;
    virtual std::string status() const = 0;

    virtual size_t keyCount() const = 0;
    virtual KeyPoint position(size_t slot) const = 0;
    virtual std::optional<size_t> slot(Key key) const = 0;

    virtual void configure(SceneOptions const& options) = 0;
    virtual void showScene(Scene scene) = 0;
    virtual void pushOverlay(Overlay overlay) = 0;
    virtual void pushAudio(AudioFrame audio) = 0;

    Overlay blankOverlay() const {
        return Overlay(this->keyCount());
    }
};

std::unique_ptr<Device> createDevice(std::string_view id);

}
