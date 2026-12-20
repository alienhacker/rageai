#pragma once

#include <string>
#include <vector>
#include <functional>
#include <atomic>
#include <thread>
#include <mutex>
#include <queue>
#include <condition_variable>
#include <memory>

namespace rage {
namespace voice {

struct AudioDevice {
    int index = -1;
    std::string name;
    int max_input_channels = 0;
    int max_output_channels = 0;
    double default_sample_rate = 16000.0;
};

class VoiceEngine {
public:
    using TranscriptionCallback = std::function<void(const std::string& text)>;
    using AutoAudioCallback = std::function<void(const std::vector<float>& audio)>;

    VoiceEngine();
    ~VoiceEngine();

    bool available() const { return available_; }
    std::string last_error() const { return last_error_; }

    // Device management
    std::vector<AudioDevice> list_input_devices();
    std::vector<AudioDevice> list_output_devices();
    void set_input_device(int index);
    void set_output_device(int index);
    void set_energy_threshold(float t);

    // Manual recording
    bool start_recording();
    std::string stop_recording_and_transcribe();

    // Auto voice (continuous listening)
    bool start_auto_voice();
    void stop_auto_voice();
    bool auto_voice_active() const { return auto_voice_active_; }
    void set_auto_callback(AutoAudioCallback cb);
    void pause_auto_listening();
    void resume_auto_listening();

    // TTS
    void set_tts_enabled(bool enabled);
    bool tts_enabled() const { return tts_enabled_; }
    void set_tts_voice(const std::string& voice);
    void set_tts_rate(const std::string& rate);   // e.g. "+0%", "+20%"
    void speak(const std::string& text);
    void speak_sentences(const std::string& text);
    void barge_in();          // stop current speech
    void wait_for_tts();

    // Whisper model
    void set_whisper_model(const std::string& model_name);
    std::string whisper_model() const { return whisper_model_; }

    void shutdown();

private:
    void tts_worker();
    void auto_loop();
    std::string transcribe(const std::vector<float>& audio);
    bool play_audio_file(const std::string& path);

    bool available_ = false;
    std::string last_error_;

    int input_device_ = -1;
    int output_device_ = -1;
    float energy_threshold_ = 0.015f;
    int sample_rate_ = 16000;

    // Recording state
    std::atomic<bool> is_recording_{false};
    std::vector<float> audio_chunks_;
    std::mutex audio_mutex_;

    // Auto voice
    std::atomic<bool> auto_voice_active_{false};
    std::atomic<bool> auto_stop_{false};
    std::atomic<bool> auto_pause_{false};
    std::thread auto_thread_;
    AutoAudioCallback auto_callback_;

    // TTS
    std::atomic<bool> tts_enabled_{false};
    std::string tts_voice_ = "en-US-AriaNeural";
    std::string tts_rate_ = "+0%";
    std::queue<std::string> tts_queue_;
    std::mutex tts_mutex_;
    std::condition_variable tts_cv_;
    std::atomic<bool> tts_running_{true};
    std::atomic<bool> currently_speaking_{false};
    std::thread tts_thread_;

    // Whisper
    std::string whisper_model_ = "base.en";
    // In a full build this would hold a whisper_context*
    void* whisper_ctx_ = nullptr;
};

} // namespace voice
} // namespace rage
