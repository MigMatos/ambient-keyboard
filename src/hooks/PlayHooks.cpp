#include "../ambient/Director.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/LevelPage.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

// D-1201
class $modify(AmbientPlayLayer, PlayLayer) {
    void levelComplete() {
        PlayLayer::levelComplete();
        ambient::Director::get().onLevelComplete(m_isPracticeMode);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        ambient::Director::get().onLevelReset();
    }
};

class $modify(AmbientLevelInfoLayer, LevelInfoLayer) {
    void onPlay(CCObject* sender) {
        ambient::Director::get().onPlayPressed();
        LevelInfoLayer::onPlay(sender);
    }
};

class $modify(AmbientEditLevelLayer, EditLevelLayer) {
    void onPlay(CCObject* sender) {
        ambient::Director::get().onPlayPressed();
        EditLevelLayer::onPlay(sender);
    }
};

class $modify(AmbientLevelPage, LevelPage) {
    void onPlay(CCObject* sender) {
        ambient::Director::get().onPlayPressed();
        LevelPage::onPlay(sender);
    }
};
