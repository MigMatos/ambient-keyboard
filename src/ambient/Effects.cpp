#include "Effects.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace ambient::effects {

namespace {

constexpr float kTau = 2.f * std::numbers::pi_v<float>;
constexpr std::array kLoadingKeys {Key::F1, Key::F2, Key::F3, Key::F4};
constexpr std::array kProgressKeys {Key::F5, Key::F6, Key::F7, Key::F8};

float smooth(float edge0, float edge1, float x) {
    auto t = std::clamp((x - edge0) / (edge1 - edge0), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

float perceptual(float v) {
    return v * v;
}

template <size_t N>
void fill(Device const& device, Overlay& out, std::array<Key, N> const& keys, Rgb color, float value) {
    auto steps = std::clamp(value, 0.f, 1.f) * static_cast<float>(N);
    for (size_t i = 0; i < N; i++) {
        auto slot = device.slot(keys[i]);
        if (!slot) continue;
        auto level = std::clamp(steps - static_cast<float>(i), 0.f, 1.f);
        out[*slot] = scale(color, perceptual(level));
    }
}

}

Rgb mix(Rgb a, Rgb b, float t) {
    auto lerp = [t](uint8_t x, uint8_t y) {
        return static_cast<uint8_t>(std::lround(x + (y - x) * std::clamp(t, 0.f, 1.f)));
    };
    return {lerp(a.r, b.r), lerp(a.g, b.g), lerp(a.b, b.b)};
}

Rgb scale(Rgb c, float v) {
    v = std::clamp(v, 0.f, 1.f);
    return {
        static_cast<uint8_t>(std::lround(c.r * v)),
        static_cast<uint8_t>(std::lround(c.g * v)),
        static_cast<uint8_t>(std::lround(c.b * v)),
    };
}

float breath(float time, float period) {
    return perceptual(0.5f - 0.5f * std::cos(time / period * kTau));
}

// D-1101
void garage(Device const& device, Overlay& out, Rgb first, Rgb second, float time) {
    for (size_t slot = 0; slot < device.keyCount(); slot++) {
        auto p = device.position(slot);
        auto edge = p.y < 0.15f || p.y > 0.82f || p.x < 0.1f || p.x > 0.92f;
        if (edge) {
            auto angle = std::atan2(p.y - 0.48f, (p.x - 0.5f) * 1.8f) / kTau + time * 0.07f;
            out[slot] = mix(first, second, 0.5f - 0.5f * std::cos(angle * kTau));
            continue;
        }
        auto split = smooth(0.36f, 0.64f, p.x + 0.05f * std::sin(time * 0.9f + p.y * 4.f));
        out[slot] = scale(mix(first, second, split), 0.78f);
    }
}

// D-1102
void loading(Device const& device, Overlay& out, float progress) {
    fill(device, out, kLoadingKeys, {0, 255, 40}, progress);
}

// D-1103
void playFlash(Device const& device, Overlay& out, float age) {
    if (age < 0.f || age > 0.9f) return;
    auto front = age / 0.55f * 0.95f;
    auto tail = perceptual(std::max(0.f, 1.f - age / 0.9f)) * 0.35f;
    for (size_t slot = 0; slot < device.keyCount(); slot++) {
        auto reserved = std::any_of(kLoadingKeys.begin(), kLoadingKeys.end(), [&](Key key) {
            return device.slot(key) == slot;
        });
        if (reserved) continue;
        auto p = device.position(slot);
        auto distance = std::hypot((p.x - 0.5f) * 1.6f, p.y - 0.5f);
        auto ring = std::exp(-std::pow((distance - front) / 0.11f, 2.f));
        out[slot] = scale({255, 255, 255}, std::max(ring, tail));
    }
}

// D-1104
void progress(Device const& device, Overlay& out, Rgb color, float value) {
    fill(device, out, kProgressKeys, color, value);
}

void progressIdle(Device const& device, Overlay& out, Rgb color, float time) {
    auto level = 0.12f + 0.88f * breath(time, 2.6f);
    for (auto key : kProgressKeys) {
        if (auto slot = device.slot(key)) out[*slot] = scale(color, level);
    }
}

}
