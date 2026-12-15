#include "Director.hpp"
#include "Effects.hpp"

#include <Geode/Geode.hpp>

using namespace geode::prelude;

namespace ambient {

Director& Director::get() {
    static auto instance = new Director();
    return *instance;
}

Device* Director::device() const {
    return m_device.get();
}

float Director::seconds() const {
    return std::chrono::duration<float>(std::chrono::steady_clock::now() - m_origin).count();
}

void Director::start() {
    m_options = readOptions();
    if (!m_options.enabled) {
        this->stop();
        return;
    }
    if (!m_device) {
        m_device = createDevice(m_options.device);
        if (!m_device) return;
        m_device->start();
        m_last = m_device->blankOverlay();
    }
    if (m_options.darkMode == "player") m_options.scenes.darkColor = this->playerColor(false);
    m_device->configure(m_options.scenes);
    if (!m_scheduled) {
        CCScheduler::get()->scheduleSelector(schedule_selector(Director::tick), this, 1.f / 20.f, false);
        m_scheduled = true;
        log::info("Director scheduled");
    }
}

void Director::stop() {
    m_audio.stop();
    if (m_scheduled) {
        CCScheduler::get()->unscheduleSelector(schedule_selector(Director::tick), this);
        m_scheduled = false;
    }
    if (m_device) {
        m_device->stop();
        m_device.reset();
    }
}

void Director::reload() {
    this->start();
}

void Director::onPlayPressed() {
    m_playAt = this->seconds();
}

void Director::onLevelComplete(bool practice) {
    m_completed = true;
    m_practice = practice;
    m_completeAt = this->seconds();
}

void Director::onLevelReset() {
    m_completed = false;
}

Rgb Director::playerColor(bool secondary) const {
    auto gm = GameManager::get();
    auto c = gm->colorForIdx(secondary ? gm->getPlayerColor2() : gm->getPlayerColor());
    return {c.r, c.g, c.b};
}

Rgb Director::progressColor() const {
    if (m_options.progressColor == ProgressColor::Player) return this->playerColor(false);
    return {150, 255, 180};
}

bool Director::progressVisible() const {
    switch (m_options.progress) {
        case ProgressMode::Off: return false;
        case ProgressMode::FollowGame: return GameManager::get()->m_showProgressBar;
        case ProgressMode::Always: return true;
    }
    return true;
}

// D-1001
Director::Stage Director::detect(float& loadingProgress) {
    auto play = PlayLayer::get();
    auto scene = CCDirector::get()->getRunningScene();
    if (!play && typeinfo_cast<CCTransitionScene*>(scene)) {
        return m_stage == Stage::Loading ? Stage::Menu : m_stage;
    }
    if (play) {
        if (!m_hadPlayLayer && this->seconds() - m_playAt > 1.5f) m_playAt = this->seconds();
        m_hadPlayLayer = true;
        if (play->isRunning()) m_playRunning = true;
        else if (m_playRunning) return Stage::Menu;
        if (!m_playRunning) {
            auto value = play->m_loadingProgress;
            loadingProgress = value > 1.01f ? value / 100.f : value;
            return Stage::Loading;
        }
        if (m_completed) {
            if (m_practice) return Stage::Finished;
            return this->seconds() - m_completeAt < m_options.celebrateSeconds ? Stage::Celebrate : Stage::Finished;
        }
        if (scene && scene->getChildByType<PauseLayer>(0)) return Stage::Paused;
        return Stage::Level;
    }
    m_hadPlayLayer = false;
    m_playRunning = false;
    m_completed = false;
    if (scene && (scene->getChildByType<GJGarageLayer>(0) || (scene->getChildByType<ProfilePage>(0) && scene->getChildByType<ProfilePage>(0)->m_ownProfile))) {
        return Stage::Garage;
    }
    return Stage::Menu;
}

// D-1002
void Director::tick(float) {
    if (!m_device) return;
    auto now = this->seconds();
    if (m_options.darkMode == "player" && now - m_colorsCheckedAt > 2.f) {
        m_colorsCheckedAt = now;
        m_options.scenes.darkColor = this->playerColor(false);
        m_device->configure(m_options.scenes);
    }
    float loadingProgress = 0.f;
    auto stage = this->detect(loadingProgress);
    if (stage != m_stage) log::info("Stage {} -> {}", static_cast<int>(m_stage), static_cast<int>(stage));
    m_stage = stage;

    Scene scene = Scene::Ambient;
    auto overlay = m_device->blankOverlay();
    switch (m_stage) {
        case Stage::Menu:
            break;
        case Stage::Garage:
            if (m_options.garageGlow) effects::garage(*m_device, overlay, this->playerColor(false), this->playerColor(true), now);
            break;
        case Stage::Loading:
            if (m_options.loadingKeys) effects::loading(*m_device, overlay, loadingProgress);
            break;
        case Stage::Level:
            scene = Scene::Level;
            if (this->progressVisible() && !PlayLayer::get()->m_isPlatformer) {
                effects::progress(*m_device, overlay, this->progressColor(), PlayLayer::get()->getCurrentPercent() / 100.f);
            }
            break;
        case Stage::Paused:
            scene = Scene::Level;
            if (this->progressVisible()) effects::progressIdle(*m_device, overlay, this->progressColor(), now);
            break;
        case Stage::Celebrate:
            scene = Scene::Celebrate;
            break;
        case Stage::Finished:
            scene = m_practice ? Scene::Practice : Scene::Complete;
            break;
    }
    if (m_options.playFlash) effects::playFlash(*m_device, overlay, now - m_playAt);

    m_device->showScene(scene);
    if (scene == Scene::Level && m_options.scenes.audio && (m_options.scenes.darkRatio > 0.f || m_options.scenes.musicReactive)) {
        m_device->pushAudio(m_audio.sample());
    } else {
        m_audio.stop();
        m_device->pushAudio({});
    }
    if (overlay != m_last) {
        m_last = overlay;
        m_device->pushOverlay(std::move(overlay));
    }
}

}
