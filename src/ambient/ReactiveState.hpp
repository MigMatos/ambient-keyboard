#pragma once

#include <algorithm>
#include <cmath>

namespace ambient {

// D-1402
struct DarkLatch {
    float inside = 0.f;
    float outside = 0.f;
    float mix = 0.f;
    bool active = false;

    void step(bool dark, float dt, float hold, float fadeIn, float fadeOut) {
        if (dark) {
            inside += dt;
            outside = 0.f;
            if (inside >= hold) active = true;
        } else {
            outside += dt;
            if (!active || outside >= 1.f) {
                inside = 0.f;
                active = false;
            }
        }
        float span = active ? fadeIn : fadeOut;
        float target = active ? 1.f : 0.f;
        mix = span <= 0.f ? target : mix + std::clamp(target - mix, -dt / span, dt / span);
    }
};

// D-1403
struct MusicEnvelope {
    float average = 0.f;
    float fast = 0.f;
    float previous = 0.f;
    float rising = 0.f;
    float build = 0.f;
    float punch = 0.f;
    float cooldown = 0.f;
    float age = 0.f;

    void step(float level, float bass, float dt) {
        age += dt;
        cooldown = std::max(0.f, cooldown - dt);
        punch = std::max(0.f, punch - dt / 0.3f);
        float energy = level * 0.45f + bass * 0.55f;
        fast += (energy - fast) * (1.f - std::exp(-dt / 0.12f));
        bool onset = age > 0.4f && energy > 0.12f && energy > average * 1.45f + 0.035f && energy > previous + 0.025f;
        if (onset && cooldown <= 0.f) {
            punch = 1.f;
            cooldown = 0.22f;
        }
        rising = fast > average + 0.025f && level > 0.08f ? rising + dt : std::max(0.f, rising - dt * 2.f);
        build = rising > 0.6f ? std::clamp((fast - average) * 4.f, 0.f, 1.f) : std::max(0.f, build - dt * 2.f);
        if (build > 0.15f && onset && energy > 0.65f) punch = 1.f;
        average += (energy - average) * (1.f - std::exp(-dt / 1.8f));
        previous = energy;
    }
};

}
