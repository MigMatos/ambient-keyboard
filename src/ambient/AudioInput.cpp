#include "AudioInput.hpp"

#include <Geode/Geode.hpp>
#include <algorithm>
#include <cmath>

namespace ambient {

AudioInput::~AudioInput() {
    this->stop();
}

void AudioInput::stop() {
    if (!m_fft) return;
    if (m_group) m_group->removeDSP(m_fft);
    m_fft->release();
    m_fft = nullptr;
    m_group = nullptr;
}

AudioFrame AudioInput::sample() {
    AudioFrame frame;
    if (!m_fft) {
        auto system = FMODAudioEngine::sharedEngine()->m_system;
        if (!system || system->getMasterChannelGroup(&m_group) != FMOD_OK) return frame;
        if (system->createDSPByType(FMOD_DSP_TYPE_FFT, &m_fft) != FMOD_OK) return frame;
        if (m_fft->setParameterInt(FMOD_DSP_FFT_WINDOWSIZE, 1024) != FMOD_OK ||
            m_fft->setParameterInt(FMOD_DSP_FFT_WINDOWTYPE, FMOD_DSP_FFT_WINDOW_HANNING) != FMOD_OK ||
            m_group->addDSP(FMOD_CHANNELCONTROL_DSP_TAIL, m_fft) != FMOD_OK) {
            this->stop();
            return frame;
        }
    }
    FMOD_DSP_PARAMETER_FFT* spectrum = nullptr;
    unsigned int bytes = 0;
    if (m_fft->getParameterData(FMOD_DSP_FFT_SPECTRUMDATA, reinterpret_cast<void**>(&spectrum), &bytes, nullptr, 0) != FMOD_OK ||
        !spectrum || spectrum->length < 2 || spectrum->numchannels < 1) return frame;
    auto bins = spectrum->length / 2;
    for (size_t band = 0; band < frame.bands.size(); ++band) {
        auto lo = std::max(1, static_cast<int>(std::pow(static_cast<float>(bins), band / 16.f)));
        auto hi = std::min(bins, std::max(lo + 1, static_cast<int>(std::pow(static_cast<float>(bins), (band + 1) / 16.f))));
        float peak = 0.f;
        for (int channel = 0; channel < std::min(spectrum->numchannels, 32); ++channel) {
            if (!spectrum->spectrum[channel]) continue;
            for (int bin = lo; bin < hi; ++bin) peak = std::max(peak, spectrum->spectrum[channel][bin]);
        }
        frame.bands[band] = std::clamp(std::sqrt(peak) * 2.f, 0.f, 1.f);
        frame.level = std::max(frame.level, frame.bands[band]);
    }
    frame.valid = true;
    return frame;
}

}
