#pragma once

#include "../keyboard/Device.hpp"
#include <Geode/fmod/fmod.hpp>

namespace ambient {

// D-1401
class AudioInput {
public:
    ~AudioInput();
    AudioFrame sample();
    void stop();

private:
    FMOD::DSP* m_fft = nullptr;
    FMOD::ChannelGroup* m_group = nullptr;
};

}
