#pragma once

#include "../Device.hpp"
#include "../../ambient/ReactiveState.hpp"
#include <windows.h>
#include <array>
#include <span>

namespace ambient::k500 {

// D-1404
class Reactive {
public:
    ~Reactive();
    Overlay render(SceneOptions const& options, AudioFrame const& audio, float dt, float time);
    Overlay renderPixels(SceneOptions const& options, AudioFrame const& audio, float dt, float time, std::span<uint32_t const> pixels);
    void reset();

private:
    bool capture();
    Rgb tint(std::span<uint32_t const> pixels, float vivid) const;

    static constexpr int Width = 64;
    static constexpr int Height = 36;
    HWND m_window = nullptr;
    HDC m_dc = nullptr;
    HBITMAP m_bitmap = nullptr;
    HGDIOBJ m_original = nullptr;
    uint32_t* m_pixels = nullptr;
    float m_darkRatio = 0.f;
    DarkLatch m_dark;
    MusicEnvelope m_music;
    Rgb m_tint {255, 255, 255};
};

}
