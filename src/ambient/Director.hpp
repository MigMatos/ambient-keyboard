#pragma once

#include "Options.hpp"
#include "AudioInput.hpp"

#include <Geode/cocos/cocoa/CCObject.h>
#include <chrono>
#include <memory>

namespace ambient {

class Director final : public cocos2d::CCObject {
public:
    static Director& get();

    void start();
    void stop();
    void reload();

    void onPlayPressed();
    void onLevelComplete(bool practice);
    void onLevelReset();

    Device* device() const;

private:
    enum class Stage { Menu, Garage, Loading, Level, Paused, Celebrate, Finished };

    void tick(float);
    Stage detect(float& loadingProgress);
    float seconds() const;
    Rgb playerColor(bool secondary) const;
    Rgb progressColor() const;
    bool progressVisible() const;

    Options m_options;
    AudioInput m_audio;
    std::unique_ptr<Device> m_device;
    std::chrono::steady_clock::time_point m_origin = std::chrono::steady_clock::now();
    Stage m_stage = Stage::Menu;
    Overlay m_last;
    float m_playAt = -10.f;
    float m_completeAt = -10.f;
    bool m_completed = false;
    bool m_practice = false;
    bool m_hadPlayLayer = false;
    bool m_playRunning = false;
    bool m_scheduled = false;
    float m_colorsCheckedAt = -10.f;
};

}
