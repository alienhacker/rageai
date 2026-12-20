#include "voice/voice_engine.hpp"
#include "voice/audio_devices.hpp"
#include "utils.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <regex>
#include <cstdlib>
#include <chrono>
#include <cmath>

namespace rage {
namespace voice {

VoiceEngine::VoiceEngine() {
    // Detect basic capability
#ifdef RAGE_HAS_VOICE
    available_ = true;
    last_error_.clear();
    // Start TTS worker
    tts_thread_ = std::thread(&VoiceEngine::tts_worker, this);
#else
    available_ = false;
    last_error_ = "Voice support not compiled in";
#endif
}

VoiceEngine::~VoiceEngine() {
    shutdown();
}

void VoiceEngine::shutdown() {
    stop_auto_voice();
    tts_running_ = false;
    tts_cv_.notify_all();
    if (tts_thread_.joinable()) tts_thread_.join();
    if (auto_thread_.joinable()) auto_thread_.join();
}

std::vector<AudioDevice> VoiceEngine::list_input_devices() {
    return query_input_devices();
}

std::vector<AudioDevice> VoiceEngine::list_output_devices() {
    return query_output_devices();
}

void VoiceEngine::set_input_device(int index) { input_device_ = index; }
void VoiceEngine::set_output_device(int index) { output_device_ = index; }
void VoiceEngine::set_energy_threshold(float t) {
    energy_threshold_ = std::max(0.001f, t);
}

bool VoiceEngine::start_recording() {
    if (!available_ || is_recording_) return false;
    std::lock_guard<std::mutex> lock(audio_mutex_);
    audio_chunks_.clear();
    is_recording_ = true;
    // In full build: open PortAudio input stream and collect samples
    std::cout << color::DIM << "[voice] recording started (stub – connect PortAudio + whisper.cpp)\n"
              << color::RESET;
    return true;
}

std::string VoiceEngine::stop_recording_and_transcribe() {
    if (!is_recording_) return "";
    is_recording_ = false;
    std::vector<float> audio;
    {
        std::lock_guard<std::mutex> lock(audio_mutex_);
        audio = audio_chunks_;
        audio_chunks_.clear();
    }
    return transcribe(audio);
}

std::string VoiceEngine::transcribe(const std::vector<float>& audio) {
    if (audio.empty()) {
        // Stub returns empty so UI stays honest
        return "";
    }
    // Full implementation would call whisper_full() from whisper.cpp
    // For now we return a placeholder so the pipeline is visible
    return "[transcription stub – link whisper.cpp and feed PCM audio]";
}

bool VoiceEngine::start_auto_voice() {
    if (!available_ || auto_voice_active_) return false;
    auto_voice_active_ = true;
    auto_stop_ = false;
    auto_pause_ = false;
    auto_thread_ = std::thread(&VoiceEngine::auto_loop, this);
    return true;
}

void VoiceEngine::stop_auto_voice() {
    auto_voice_active_ = false;
    auto_stop_ = true;
    if (auto_thread_.joinable()) auto_thread_.join();
}

void VoiceEngine::set_auto_callback(AutoAudioCallback cb) {
    auto_callback_ = std::move(cb);
}

void VoiceEngine::pause_auto_listening() { auto_pause_ = true; }
void VoiceEngine::resume_auto_listening() { auto_pause_ = false; }

void VoiceEngine::auto_loop() {
    // Simplified continuous listening loop.
    // Real version uses a ring buffer + energy VAD + silence timeout.
    while (!auto_stop_) {
        if (auto_pause_) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        // When real audio arrives and VAD fires, call auto_callback_(pcm)
    }
    auto_voice_active_ = false;
}

void VoiceEngine::set_tts_enabled(bool enabled) {
    tts_enabled_ = enabled;
    if (!enabled) {
        std::lock_guard<std::mutex> lock(tts_mutex_);
        while (!tts_queue_.empty()) tts_queue_.pop();
    }
}

void VoiceEngine::set_tts_voice(const std::string& voice) { tts_voice_ = voice; }
void VoiceEngine::set_tts_rate(const std::string& rate) { tts_rate_ = rate; }

void VoiceEngine::speak(const std::string& text) {
    if (!available_ || !tts_enabled_ || text.empty()) return;
    {
        std::lock_guard<std::mutex> lock(tts_mutex_);
        tts_queue_.push(text);
    }
    tts_cv_.notify_one();
}

void VoiceEngine::speak_sentences(const std::string& text) {
    if (!available_ || !tts_enabled_ || text.empty()) return;
    // Split on sentence boundaries
    std::regex re(R"((?<=[.!?])\s+)");
    std::sregex_token_iterator it(text.begin(), text.end(), re, -1);
    std::sregex_token_iterator end;
    for (; it != end; ++it) {
        std::string s = trim(*it);
        if (!s.empty()) speak(s);
    }
}

void VoiceEngine::barge_in() {
    std::lock_guard<std::mutex> lock(tts_mutex_);
    while (!tts_queue_.empty()) tts_queue_.pop();
    // Real build would also stop the audio playback device
}

void VoiceEngine::wait_for_tts() {
    while (true) {
        bool empty, speaking;
        {
            std::lock_guard<std::mutex> lock(tts_mutex_);
            empty = tts_queue_.empty();
            speaking = currently_speaking_;
        }
        if (empty && !speaking) return;
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
}

void VoiceEngine::set_whisper_model(const std::string& model_name) {
    whisper_model_ = model_name;
    // Real build: reload whisper context in background
    std::cout << color::DIM << "[voice] Whisper model set to " << model_name
              << " (reload requires whisper.cpp)\n" << color::RESET;
}

void VoiceEngine::tts_worker() {
    while (tts_running_) {
        std::string text;
        {
            std::unique_lock<std::mutex> lock(tts_mutex_);
            tts_cv_.wait_for(lock, std::chrono::milliseconds(100),
                             [this] { return !tts_queue_.empty() || !tts_running_; });
            if (!tts_running_) break;
            if (tts_queue_.empty()) continue;
            text = tts_queue_.front();
            tts_queue_.pop();
        }
        if (!tts_enabled_ || text.empty()) continue;

        currently_speaking_ = true;
        // Prefer system TTS if available, otherwise print
        // Linux options: espeak-ng, festival, or call edge-tts via python one-liner
        std::string cmd = "espeak-ng -v en \"" + text + "\" 2>/dev/null";
        int rc = std::system(cmd.c_str());
        if (rc != 0) {
            // Fallback: just log
            std::cout << color::MAGENTA << "[TTS] " << text << color::RESET << "\n";
        }
        currently_speaking_ = false;
    }
}

bool VoiceEngine::play_audio_file(const std::string& /*path*/) {
    return false; // stub
}

} // namespace voice
} // namespace rage
