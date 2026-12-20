#pragma once

#include "voice/voice_engine.hpp"
#include <vector>
#include <string>

namespace rage {
namespace voice {

std::vector<AudioDevice> query_input_devices();
std::vector<AudioDevice> query_output_devices();

// Simple test helpers
float test_input_rms(int device_index, double seconds = 2.0);
bool test_output_tone(int device_index, const std::string& tts_voice = "en-US-AriaNeural");

} // namespace voice
} // namespace rage
