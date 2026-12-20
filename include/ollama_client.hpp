#pragma once

#include <string>
#include <vector>
#include <functional>
#include <mutex>
#include <optional>

namespace rage {

struct OllamaModel {
    std::string name;
    std::string size;
    std::string modified;
};

class OllamaClient {
public:
    using StreamCallback = std::function<void(const std::string& event, const std::string& data)>;

    explicit OllamaClient(const std::string& host = "http://localhost:11434");

    // Connection
    bool refresh();
    bool is_connected() const;
    std::string last_error() const { return last_error_; }

    // Models
    std::vector<std::string> list_models() const;
    std::optional<std::string> current_model() const;
    bool set_model(const std::string& model);

    // Generation (streaming)
    // callback events: "chunk", "complete", "error"
    void generate_stream(const std::string& prompt,
                         StreamCallback callback,
                         double temperature = 0.7,
                         const std::string& system_prompt = "");

    std::string host() const { return host_; }

private:
    bool ping();
    std::vector<std::string> fetch_models();
    static size_t write_callback(char* ptr, size_t size, size_t nmemb, void* userdata);
    static size_t stream_callback(char* ptr, size_t size, size_t nmemb, void* userdata);

    std::string host_;
    std::string chat_endpoint_;
    std::string tags_endpoint_;
    bool available_ = false;
    std::vector<std::string> models_;
    std::optional<std::string> current_model_;
    mutable std::string last_error_;
    mutable std::mutex mutex_;
};

} // namespace rage
