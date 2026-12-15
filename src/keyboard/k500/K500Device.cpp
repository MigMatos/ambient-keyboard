#include "K500Device.hpp"
#include "K500Layout.hpp"
#include "Pipe.hpp"
#include "Reactive.hpp"

#include <Geode/loader/Log.hpp>
#include <algorithm>
#include <array>

using namespace geode::prelude;

namespace ambient::k500 {

namespace {

constexpr auto kAppId = "migmatos.ambient-keyboard";
constexpr auto kAppName = "Ambient Keyboard (Geometry Dash)";

constexpr std::array<std::pair<Key, uint16_t>, 18> kKeyIds {{
    {Key::Esc, 1}, {Key::F1, 2}, {Key::F2, 3}, {Key::F3, 4}, {Key::F4, 5},
    {Key::F5, 6}, {Key::F6, 7}, {Key::F7, 8}, {Key::F8, 9},
    {Key::W, 36}, {Key::A, 55}, {Key::S, 56}, {Key::D, 57},
    {Key::Up, 81}, {Key::Left, 89}, {Key::Down, 90}, {Key::Right, 91},
    {Key::Space, 85},
}};

std::string sceneId(Scene scene) {
    switch (scene) {
        case Scene::Ambient: return std::string(kAppId) + ".ambient";
        case Scene::Level: return std::string(kAppId) + ".level";
        case Scene::LevelReactive: return std::string(kAppId) + ".level-reactive";
        case Scene::Celebrate: return std::string(kAppId) + ".celebrate";
        case Scene::Practice: return std::string(kAppId) + ".practice";
        case Scene::Complete: return std::string(kAppId) + ".complete";
    }
    return kAppId;
}

matjson::Value color(Rgb c) {
    return std::vector<matjson::Value> {c.r / 255.0, c.g / 255.0, c.b / 255.0};
}

matjson::Value layer(std::string const& engine, std::vector<matjson::Value> palette) {
    auto value = matjson::makeObject({
        {"name", engine},
        {"engine", engine},
        {"enabled", true},
        {"opacity", 1.0},
        {"blend", "normal"},
        {"speed", 0.65},
        {"scale", 1.0},
        {"angle", 0.0},
        {"palette", std::move(palette)},
        {"color_mode", "single"},
        {"mask", std::vector<matjson::Value> {}},
        {"reverse", false},
        {"seed", 1},
    });
    return value;
}

matjson::Value capture(SceneOptions const& options, int fps, int smoothing) {
    return matjson::makeObject({
        {"application", options.gamePath},
        {"application_foreground_only", false},
        {"video_fps", fps},
        {"audio_fps", 60},
        {"monitor", 0},
        {"follow_active_monitor", true},
        {"region", nullptr},
        {"fallback", std::vector<matjson::Value> {0.0, 0.0, 0.0}},
        {"audio_device", ""},
        {"audio_application", options.gamePath},
        {"smoothing_ms", smoothing},
    });
}

matjson::Value settings(SceneOptions const& options, int fps, float minimum, int smoothing = 0) {
    return matjson::makeObject({
        {"enabled", true},
        {"brightness", nullptr},
        {"brightness_min", minimum},
        {"brightness_max", nullptr},
        {"brightness_min_threshold", minimum > 0.f ? 0.06 : 0.0},
        {"render_fps", std::max(fps, 15)},
        {"device_fps", 20},
        {"capture", capture(options, fps, smoothing)},
    });
}

matjson::Value fade(int duration) {
    return matjson::makeObject({
        {"enabled", true},
        {"effect", "fade"},
        {"duration_ms", duration},
        {"reverse", false},
        {"palette", std::vector<matjson::Value> {color({255, 255, 255})}},
        {"color_style", "preserve"},
        {"origin", "center"},
        {"origin_keys", std::vector<matjson::Value> {}},
    });
}

matjson::Value profile(Scene scene, std::string const& name, std::vector<matjson::Value> layers, matjson::Value settingsValue) {
    return matjson::makeObject({
        {"id", sceneId(scene)},
        {"name", name},
        {"rules", std::vector<matjson::Value> {}},
        {"scene", matjson::makeObject({
            {"name", name},
            {"layers", std::move(layers)},
            {"blackout", std::vector<matjson::Value> {}},
        })},
        {"assignments", matjson::Value::object()},
        {"remaps", matjson::Value::object()},
        {"settings", std::move(settingsValue)},
        {"entry", fade(350)},
        {"exit", fade(250)},
    });
}

matjson::Value finishProfile(Scene scene, std::string const& name, Rgb tint, SceneOptions const& options) {
    std::vector<matjson::Value> keys;
    for (auto key : {Key::Esc, Key::W, Key::A, Key::S, Key::D, Key::Up, Key::Down, Key::Left, Key::Right, Key::Space}) {
        for (auto const& [k, id] : kKeyIds) {
            if (k == key) keys.push_back(id);
        }
    }
    auto base = layer("solid", {color({0, 0, 0})});
    auto breathe = layer("breathe", {color(tint)});
    breathe["mask"] = keys;
    breathe["period_ms"] = 2600;
    breathe["intensity_min"] = 0.12;
    breathe["intensity_max"] = 1.0;
    return profile(scene, name, {base, breathe}, settings(options, options.menuFps, 0.f));
}

}

K500Device::K500Device() : m_overlay(kLayout.size()) {}

K500Device::~K500Device() {
    this->stop();
}

std::string_view K500Device::name() const {
    return "K500-B94 (K500 Studio)";
}

void K500Device::start() {
    if (m_running.exchange(true)) return;
    m_pipe = defaultPipeName();
    m_worker = std::thread([this] { this->run(); });
}

void K500Device::stop() {
    if (!m_running.exchange(false)) return;
    m_wake.notify_all();
    if (m_worker.joinable()) m_worker.join();
    if (!m_session.empty()) {
        (void)request(m_pipe, matjson::makeObject({{"op", "api.close"}, {"session", m_session}}));
        m_session.clear();
    }
    m_ready = false;
}

bool K500Device::ready() const {
    return m_ready;
}

std::string K500Device::status() const {
    std::lock_guard lock(m_mutex);
    return m_status;
}

size_t K500Device::keyCount() const {
    return kLayout.size();
}

KeyPoint K500Device::position(size_t slot) const {
    if (slot >= kLayout.size()) return {};
    return {kLayout[slot].x, kLayout[slot].y};
}

std::optional<size_t> K500Device::slot(Key key) const {
    for (auto const& [k, id] : kKeyIds) {
        if (k == key) return static_cast<size_t>(id - 1);
    }
    return std::nullopt;
}

void K500Device::configure(SceneOptions const& options) {
    std::lock_guard lock(m_mutex);
    if (options == m_options && m_optionsVersion > 0) return;
    m_options = options;
    m_optionsVersion++;
    m_wake.notify_all();
}

void K500Device::showScene(Scene scene) {
    std::lock_guard lock(m_mutex);
    m_scene = scene;
    m_wake.notify_all();
}

void K500Device::pushOverlay(Overlay overlay) {
    overlay.resize(kLayout.size());
    std::lock_guard lock(m_mutex);
    m_overlay = std::move(overlay);
    m_overlayDirty = true;
    m_wake.notify_all();
}

void K500Device::pushAudio(AudioFrame audio) {
    std::lock_guard lock(m_mutex);
    m_audio = audio;
    m_audioAt = Clock::now();
}

void K500Device::setStatus(std::string text) {
    std::lock_guard lock(m_mutex);
    if (m_status != text) log::info("K500: {}", text);
    m_status = std::move(text);
}

bool K500Device::call(matjson::Value message, matjson::Value* result) {
    message["session"] = m_session;
    auto response = request(m_pipe, message);
    if (!response) {
        auto error = response.unwrapErr();
        setStatus(error);
        if (error.find("Sesi") != std::string::npos || error.find("grupo") != std::string::npos || error.find("abierto") != std::string::npos) {
            m_session.clear();
            m_ready = false;
        }
        return false;
    }
    if (result) *result = std::move(response).unwrap();
    return true;
}

bool K500Device::authorize() {
    auto identity = matjson::makeObject({
        {"op", "api.authorize"},
        {"id", kAppId},
        {"name", kAppName},
        {"kind", "application"},
        {"keys", std::vector<matjson::Value> {}},
    });
    auto started = Clock::now();
    while (m_running) {
        auto response = request(m_pipe, identity);
        if (!response) {
            setStatus(response.unwrapErr());
            return false;
        }
        auto value = std::move(response).unwrap();
        auto state = value["status"].asString().unwrapOr("");
        if (state == "approved") {
            m_session = value["session"].asString().unwrapOr("");
            setStatus("Conectado");
            return !m_session.empty();
        }
        if (state == "denied") {
            setStatus("Permiso rechazado en K500 Studio");
            return false;
        }
        if (Clock::now() - started > std::chrono::seconds(125)) {
            setStatus("Permiso pendiente en K500 Studio");
            return false;
        }
        setStatus("Esperando permiso en K500 Studio");
        std::unique_lock lock(m_mutex);
        m_wake.wait_for(lock, std::chrono::milliseconds(500), [this] { return !m_running; });
    }
    return false;
}

bool K500Device::uploadScenes(SceneOptions const& options) {
    matjson::Value group;
    if (!this->call(matjson::makeObject({{"op", "api.get"}}), &group)) return false;
    m_revision = group["revision"].asUInt().unwrapOr(0);

    auto screen = layer(options.captureEngine, {color({255, 255, 255})});
    screen["vivid"] = options.vivid;
    screen["rgb_auto"] = options.rgbAuto;
    screen["rgb_hold_ms"] = options.rgbHoldMs;
    screen["rgb_fade_in_ms"] = options.rgbFadeInMs;
    screen["rgb_fade_out_ms"] = options.rgbFadeOutMs;
    auto ambient = profile(Scene::Ambient, "Menús", {screen}, settings(options, options.menuFps, options.minBrightness));

    auto levelScreen = screen;
    std::vector<matjson::Value> levelLayers {levelScreen};
    if (options.audio) {
        auto audio = layer(options.audioStyle == "spectrum" ? "spectrum" : "equalizer", {color({255, 255, 255})});
        audio["blend"] = "brightness_mask";
        audio["audio_orientation"] = options.audioOrientation;
        audio["audio_gain"] = options.audioGain;
        audio["audio_floor"] = options.minBrightness;
        audio["audio_input_min"] = 0.02;
        audio["audio_input_max"] = 0.85;
        levelLayers.push_back(audio);
    }
    auto level = profile(Scene::Level, "Nivel", levelLayers, settings(options, options.levelFps, options.minBrightness, options.levelSmoothing));
    level["entry"] = fade(0);
    level["exit"] = fade(0);
    auto reactiveLevel = profile(Scene::LevelReactive, "Nivel reactivo", levelLayers, settings(options, options.levelFps, 0.f, options.levelSmoothing));
    reactiveLevel["entry"] = fade(0);
    reactiveLevel["exit"] = fade(0);

    auto fireworks = layer("fireworks", {color({255, 40, 40}), color({255, 200, 0}), color({0, 255, 90}), color({0, 120, 255}), color({255, 0, 200})});
    fireworks["color_mode"] = "palette";
    fireworks["speed"] = 1.4;
    auto celebrate = profile(Scene::Celebrate, "Fuegos artificiales", {layer("solid", {color({0, 0, 0})}), fireworks}, settings(options, options.menuFps, 0.f));

    auto practice = finishProfile(Scene::Practice, "Práctica completada", options.practiceColor, options);
    auto complete = finishProfile(Scene::Complete, "Nivel completado", options.completeColor, options);

    for (auto& value : {ambient, level, reactiveLevel, celebrate, practice, complete}) {
        matjson::Value result;
        if (!this->call(matjson::makeObject({{"op", "api.put"}, {"profile", value}, {"revision", m_revision}}), &result)) {
            return false;
        }
        m_revision = result["revision"].asUInt().unwrapOr(m_revision);
    }
    return true;
}

bool K500Device::activate(Scene scene) {
    matjson::Value result;
    auto ok = this->call(matjson::makeObject({{"op", "api.activate"}, {"profile_id", sceneId(scene)}, {"revision", m_revision}}), &result);
    if (ok) {
        m_revision = result["revision"].asUInt().unwrapOr(m_revision);
        return true;
    }
    matjson::Value group;
    if (this->call(matjson::makeObject({{"op", "api.get"}}), &group)) {
        m_revision = group["revision"].asUInt().unwrapOr(0);
    }
    return false;
}

bool K500Device::sendOverlay(Overlay const& overlay) {
    bool any = false;
    std::vector<matjson::Value> colors;
    colors.reserve(overlay.size());
    for (auto const& entry : overlay) {
        if (entry) {
            any = true;
            colors.push_back(std::vector<matjson::Value> {entry->r, entry->g, entry->b});
        }
        else {
            colors.push_back(nullptr);
        }
    }
    auto message = matjson::makeObject({{"op", "api.frame"}});
    message["colors"] = any ? matjson::Value(std::move(colors)) : matjson::Value(nullptr);
    return this->call(std::move(message));
}

void K500Device::run() {
    uint64_t uploaded = 0;
    std::optional<Scene> shown;
    std::optional<Scene> requested;
    bool overlayActive = false;
    auto lastSend = Clock::now();
    auto retryAt = Clock::now();
    Reactive reactive;
    Overlay overlay(kLayout.size());
    auto lastRender = Clock::now();
    auto origin = lastRender;
    bool reactiveActive = false;

    while (m_running) {
        if (m_session.empty()) {
            m_ready = false;
            if (Clock::now() >= retryAt) {
                if (this->authorize()) {
                    uploaded = 0;
                    shown.reset();
                    requested.reset();
                    overlayActive = false;
                    reactiveActive = false;
                    reactive.reset();
                }
                else {
                    retryAt = Clock::now() + std::chrono::seconds(4);
                }
            }
            std::unique_lock lock(m_mutex);
            m_wake.wait_for(lock, std::chrono::milliseconds(500), [this] { return !m_running; });
            continue;
        }

        SceneOptions options;
        uint64_t version;
        Scene scene;
        bool overlayDirty;
        AudioFrame audio;
        {
            std::unique_lock lock(m_mutex);
            auto interval = m_scene == Scene::Level ? 50 : 250;
            m_wake.wait_for(lock, std::chrono::milliseconds(interval), [&] {
                return !m_running || m_overlayDirty || m_scene != requested || m_optionsVersion != uploaded;
            });
            options = m_options;
            version = m_optionsVersion;
            scene = m_scene;
            overlayDirty = m_overlayDirty;
            if (overlayDirty) overlay = m_overlay;
            audio = m_audio;
            if (Clock::now() - m_audioAt > std::chrono::milliseconds(250)) audio = {};
            m_overlayDirty = false;
        }
        if (!m_running) break;

        if (version != uploaded && version > 0) {
            if (!this->uploadScenes(options)) continue;
            uploaded = version;
            shown.reset();
            reactive.reset();
        }
        if (uploaded == 0) continue;
        auto now = Clock::now();
        auto dt = std::clamp(std::chrono::duration<float>(now - lastRender).count(), 0.f, 0.25f);
        lastRender = now;
        Overlay frame(kLayout.size());
        bool wasReactive = reactiveActive;
        if (scene == Scene::Level && (options.darkRatio > 0.f || (options.musicReactive && options.audio))) {
            frame = reactive.render(options, audio, dt, std::chrono::duration<float>(now - origin).count());
        } else {
            reactive.reset();
        }
        reactiveActive = std::any_of(frame.begin(), frame.end(), [](auto const& v) { return v.has_value(); });
        auto effectiveScene = reactiveActive ? Scene::LevelReactive : scene;
        if (shown != effectiveScene) {
            if (!this->activate(effectiveScene)) continue;
            shown = effectiveScene;
            m_ready = true;
        }
        requested = scene;
        for (size_t i = 0; i < frame.size(); ++i) {
            if (overlay[i]) frame[i] = overlay[i];
        }
        if (overlayDirty || reactiveActive || wasReactive) {
            bool any = std::any_of(frame.begin(), frame.end(), [](auto const& v) { return v.has_value(); });
            if (any || overlayActive) {
                if (this->sendOverlay(frame)) {
                    overlayActive = any;
                    lastSend = Clock::now();
                }
                else {
                    log::warn("K500 overlay rejected: {}", this->status());
                }
            }
        }
        if (Clock::now() - lastSend > std::chrono::milliseconds(1400)) {
            this->call(matjson::makeObject({{"op", "api.heartbeat"}}));
            lastSend = Clock::now();
        }
    }
}

std::unique_ptr<Device> createK500() {
    return std::make_unique<K500Device>();
}

}
