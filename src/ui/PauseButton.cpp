#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/GeodeUI.hpp>

using namespace geode::prelude;

// D-1301
class $modify(AmbientPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        auto menu = this->getChildByID("right-button-menu");
        if (!menu) return;
        auto sprite = CircleButtonSprite::createWithSpriteFrameName("keyboard.png"_spr, 1.f, CircleBaseColor::Green, CircleBaseSize::Small);
        auto button = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(AmbientPauseLayer::onAmbientSettings));
        button->setID("ambient-settings-button"_spr);
        menu->addChild(button);
        menu->updateLayout();
    }

    void onAmbientSettings(CCObject*) {
        openSettingsPopup(Mod::get(), false);
    }
};
