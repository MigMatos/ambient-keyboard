#pragma once

#include "../Device.hpp"

#include <matjson.hpp>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace ambient::k500 {

class K500Device final : public Device {
public:
    K500Device();
    ~K500Device() override;

    std::string_view name() const override;
    void start() override;
    void stop() override;
    bool ready() const override;
    std::string status() const override;

    size_t keyCount() const override;
    KeyPoint position(size_t slot) const override;
    std::optional<size_t> slot(Key key) const override;

    void configure(SceneOptions const& options) override;
    void showScene(Scene scene) override;
    void pushOverlay(Overlay overlay) override;
    void pushAudio(AudioFrame audio) override;

private:
    using Clock = std::chrono::steady_clock;

    void run();
    bool authorize();
    bool uploadScenes(SceneOptions const& options);
    bool activate(Scene scene);
    bool sendOverlay(Overlay const& overlay);
    bool call(matjson::Value message, matjson::Value* result = nullptr);
    void setStatus(std::string text);

    std::string m_pipe;
    std::string m_session;
    uint64_t m_revision = 0;

    mutable std::mutex m_mutex;
    std::condition_variable m_wake;
    std::thread m_worker;
    std::atomic_bool m_running = false;
    std::atomic_bool m_ready = false;
    std::string m_status = "Desconectado";

    SceneOptions m_options;
    uint64_t m_optionsVersion = 0;
    Scene m_scene = Scene::Ambient;
    Overlay m_overlay;
    bool m_overlayDirty = false;
    AudioFrame m_audio;
    Clock::time_point m_audioAt {};
};

}
