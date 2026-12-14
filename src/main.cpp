#include "ambient/Director.hpp"

#include <Geode/Geode.hpp>

using namespace geode::prelude;

$on_mod(Loaded) {
    ambient::Director::get().start();
    listenForAllSettingChanges([](std::string_view, std::shared_ptr<SettingV3>) {
        ambient::Director::get().reload();
    });
}

$on_game(Exiting) {
    ambient::Director::get().stop();
}
