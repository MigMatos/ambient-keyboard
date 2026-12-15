#include "Reactive.hpp"
#include "K500Layout.hpp"
#include "../../ambient/Effects.hpp"

#include <algorithm>
#include <cmath>

namespace ambient::k500 {

namespace {

BOOL CALLBACK findWindow(HWND window, LPARAM result) {
    DWORD process = 0;
    GetWindowThreadProcessId(window, &process);
    if (process != GetCurrentProcessId() || !IsWindowVisible(window) || GetWindow(window, GW_OWNER)) return TRUE;
    RECT rect {};
    if (!GetClientRect(window, &rect) || rect.right < 100 || rect.bottom < 100) return TRUE;
    *reinterpret_cast<HWND*>(result) = window;
    return FALSE;
}

Rgb pixel(uint32_t value) {
    return {static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value)};
}

Rgb rainbow(float phase) {
    float h = (phase - std::floor(phase)) * 6.f;
    auto x = static_cast<uint8_t>((1.f - std::abs(std::fmod(h, 2.f) - 1.f)) * 255.f);
    switch (static_cast<int>(h)) {
        case 0: return {255, x, 0};
        case 1: return {x, 255, 0};
        case 2: return {0, 255, x};
        case 3: return {0, x, 255};
        case 4: return {x, 0, 255};
        default: return {255, 0, x};
    }
}

}

Reactive::~Reactive() {
    if (m_dc && m_original) SelectObject(m_dc, m_original);
    if (m_bitmap) DeleteObject(m_bitmap);
    if (m_dc) DeleteDC(m_dc);
}

void Reactive::reset() {
    m_dark = {};
    m_music = {};
    m_tint = {255, 255, 255};
}

bool Reactive::capture() {
    if (!IsWindow(m_window)) {
        m_window = nullptr;
        EnumWindows(findWindow, reinterpret_cast<LPARAM>(&m_window));
    }
    if (!m_window || IsIconic(m_window) || GetForegroundWindow() != m_window) return false;
    RECT rect {};
    if (!GetClientRect(m_window, &rect) || rect.right <= 0 || rect.bottom <= 0) return false;
    auto source = GetDC(m_window);
    if (!source) return false;
    if (!m_dc) {
        m_dc = CreateCompatibleDC(source);
        BITMAPINFO info {};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = Width;
        info.bmiHeader.biHeight = -Height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        m_bitmap = CreateDIBSection(source, &info, DIB_RGB_COLORS, reinterpret_cast<void**>(&m_pixels), nullptr, 0);
        if (m_dc && m_bitmap) {
            m_original = SelectObject(m_dc, m_bitmap);
            SetStretchBltMode(m_dc, COLORONCOLOR);
        } else {
            if (m_bitmap) DeleteObject(m_bitmap);
            if (m_dc) DeleteDC(m_dc);
            m_bitmap = nullptr;
            m_dc = nullptr;
            m_pixels = nullptr;
        }
    }
    bool ok = m_dc && m_bitmap && StretchBlt(m_dc, 0, 0, Width, Height, source, 0, 0, rect.right, rect.bottom, SRCCOPY);
    ReleaseDC(m_window, source);
    if (!ok) return false;
    GdiFlush();
    return true;
}

Rgb Reactive::tint(std::span<uint32_t const> pixels, float vivid) const {
    std::array<float, 3> sum {};
    float total = 0.f;
    for (int y = 0; y < Height; ++y) {
        for (int x = 0; x < Width; ++x) {
            auto c = pixel(pixels[y * Width + x]);
            float peak = std::max({c.r, c.g, c.b}) / 255.f;
            float low = std::min({c.r, c.g, c.b}) / 255.f;
            if (peak < 0.07f || peak - low < peak * 0.22f) continue;
            float dx = (x + 0.5f) / Width - 0.5f;
            float dy = (y + 0.5f) / Height - 0.5f;
            float weight = (peak - low) * peak / (1.f + 4.f * (dx * dx + dy * dy));
            sum[0] += (c.r / 255.f - low * vivid) * weight;
            sum[1] += (c.g / 255.f - low * vivid) * weight;
            sum[2] += (c.b / 255.f - low * vivid) * weight;
            total += weight;
        }
    }
    float peak = std::max({sum[0], sum[1], sum[2]});
    if (total <= 0.f || peak <= 0.f) return {255, 255, 255};
    return {static_cast<uint8_t>(sum[0] / peak * 255.f), static_cast<uint8_t>(sum[1] / peak * 255.f), static_cast<uint8_t>(sum[2] / peak * 255.f)};
}

Overlay Reactive::render(SceneOptions const& options, AudioFrame const& audio, float dt, float time) {
    if (!this->capture()) {
        this->reset();
        return Overlay(kLayout.size());
    }
    return this->renderPixels(options, audio, dt, time, {m_pixels, Width * Height});
}

Overlay Reactive::renderPixels(SceneOptions const& options, AudioFrame const& audio, float dt, float time, std::span<uint32_t const> pixels) {
    Overlay out(kLayout.size());
    if (pixels.size() != Width * Height) {
        this->reset();
        return out;
    }
    size_t black = 0;
    for (auto value : pixels) {
        auto c = pixel(value);
        if (std::max({c.r, c.g, c.b}) < 18) ++black;
    }
    m_darkRatio = static_cast<float>(black) / pixels.size();
    bool dark = options.darkRatio > 0.f && m_darkRatio >= options.darkRatio;
    m_dark.step(dark, dt, options.darkHoldMs / 1000.f, options.darkFadeInMs / 1000.f, options.darkFadeOutMs / 1000.f);
    if (dark || m_dark.mix == 0.f) m_tint = this->tint(pixels, options.vivid);
    float bass = *std::max_element(audio.bands.begin(), audio.bands.begin() + 6);
    m_music.step(audio.valid ? audio.level : 0.f, audio.valid ? bass : 0.f, dt);
    float musical = options.musicReactive && options.audio && audio.valid ? std::max(m_music.punch, m_music.build) : 0.f;
    float darkMix = m_dark.mix;
    if (darkMix <= 0.f && musical <= 0.f) return out;
    bool flash = m_dark.active && !dark && m_dark.outside < 1.f;
    auto tint = options.darkEngine == "auto" ? m_tint : options.darkColor.value_or(Rgb {255, 255, 255});
    for (size_t i = 0; i < kLayout.size(); ++i) {
        auto const& key = kLayout[i];
        int x = std::clamp(static_cast<int>(key.x * Width), 0, Width - 1);
        int y = std::clamp(static_cast<int>(key.y * Height), 0, Height - 1);
        auto spatial = pixel(pixels[y * Width + x]);
        auto base = tint;
        if (!options.darkEngine.empty() && options.darkEngine != "auto") {
            float phase = time * 0.08f;
            float intensity = 1.f;
            if (options.darkEngine == "wave") phase += key.x;
            else if (options.darkEngine == "radial") phase += std::hypot(key.x - 0.5f, key.y - 0.5f);
            else if (options.darkEngine == "plasma") phase += std::sin(key.x * 6.f + time) * std::cos(key.y * 6.f - time) * 0.3f;
            else if (options.darkEngine == "aurora") {
                phase = 0.3f + std::sin(key.x * 4.f + time * 0.4f) * 0.15f;
                intensity = 0.5f + std::sin(key.y * 5.f + time) * 0.5f;
            }
            base = effects::scale(rainbow(phase), intensity);
        }
        float mask = 1.f;
        if (options.audio) {
            bool horizontal = options.darkAudioOrientation == "horizontal";
            int count = horizontal ? 6 : 17;
            float frequency = horizontal ? key.y : key.x;
            int group = std::clamp(static_cast<int>(frequency * count), 0, count - 1);
            int lo = std::min(group * 16 / count, 15);
            int hi = std::min(std::max((group + 1) * 16 / count, lo + 1), 16);
            float amplitude = *std::max_element(audio.bands.begin() + lo, audio.bands.begin() + hi);
            amplitude = audio.valid ? std::clamp((amplitude * options.audioGain * options.darkAudioGain - 0.02f) / 0.83f, 0.f, 1.f) : 0.f;
            float position = horizontal ? key.x : 1.f - key.y;
            mask = options.darkAudioStyle == "spectrum" ? amplitude : amplitude < 0.001f ? 0.f : amplitude >= 0.999f ? 1.f : std::clamp((amplitude - position) * (horizontal ? 17.f : 6.f) + 0.5f, 0.f, 1.f);
        }
        auto ambient = effects::scale(base, mask);
        auto c = effects::mix(spatial, ambient, darkMix);
        if (musical > 0.f && darkMix <= 0.f) {
            auto build = effects::scale(spatial, std::clamp(audio.level * options.audioGain, 0.f, 1.f));
            auto beat = effects::scale(m_tint, m_music.punch);
            c = effects::mix(c, effects::mix(build, beat, m_music.punch), musical);
        }
        if (flash) c = spatial;
        out[i] = c;
    }
    return out;
}

}
