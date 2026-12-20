#include "voice/audio_devices.hpp"
#include "utils.hpp"
#include <iostream>
#include <cmath>
#include <chrono>
#include <thread>

#ifdef RAGE_HAS_VOICE
// PortAudio is optional; if not linked we return empty lists
#ifdef PORTAUDIO_FOUND
#include <portaudio.h>
#endif
#endif

namespace rage {
namespace voice {

std::vector<AudioDevice> query_input_devices() {
    std::vector<AudioDevice> out;
#ifdef PORTAUDIO_FOUND
    Pa_Initialize();
    int count = Pa_GetDeviceCount();
    for (int i = 0; i < count; ++i) {
        const PaDeviceInfo* info = Pa_GetDeviceInfo(i);
        if (info && info->maxInputChannels > 0) {
            AudioDevice d;
            d.index = i;
            d.name = info->name ? info->name : "unknown";
            d.max_input_channels = info->maxInputChannels;
            d.default_sample_rate = info->defaultSampleRate;
            out.push_back(d);
        }
    }
    Pa_Terminate();
#else
    // Stub device so UI still works
    AudioDevice d;
    d.index = 0;
    d.name = "System default (stub – install PortAudio)";
    d.max_input_channels = 1;
    out.push_back(d);
#endif
    return out;
}

std::vector<AudioDevice> query_output_devices() {
    std::vector<AudioDevice> out;
#ifdef PORTAUDIO_FOUND
    Pa_Initialize();
    int count = Pa_GetDeviceCount();
    for (int i = 0; i < count; ++i) {
        const PaDeviceInfo* info = Pa_GetDeviceInfo(i);
        if (info && info->maxOutputChannels > 0) {
            AudioDevice d;
            d.index = i;
            d.name = info->name ? info->name : "unknown";
            d.max_output_channels = info->maxOutputChannels;
            d.default_sample_rate = info->defaultSampleRate;
            out.push_back(d);
        }
    }
    Pa_Terminate();
#else
    AudioDevice d;
    d.index = 0;
    d.name = "System default (stub – install PortAudio)";
    d.max_output_channels = 2;
    out.push_back(d);
#endif
    return out;
}

float test_input_rms(int /*device_index*/, double seconds) {
    // Stub: return a fake quiet RMS
    std::this_thread::sleep_for(std::chrono::milliseconds(static_cast<int>(seconds * 1000)));
    return 0.002f;
}

bool test_output_tone(int /*device_index*/, const std::string& /*tts_voice*/) {
    // In a full build this would synthesize a short tone or call TTS
    std::cout << color::DIM << "[voice] output test (stub)\n" << color::RESET;
    return true;
}

} // namespace voice
} // namespace rage
