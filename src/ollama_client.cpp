#include "ollama_client.hpp"
#include "utils.hpp"

#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <sstream>
#include <iostream>
#include <cstring>

using json = nlohmann::json;

namespace rage {

// --------------------------------------------------------------------------
// Internal helpers for streaming
// --------------------------------------------------------------------------
struct StreamContext {
    OllamaClient::StreamCallback callback;
    std::string buffer;          // leftover incomplete line
    std::string full_response;
    bool had_error = false;
};

static size_t write_to_string(char* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* out = static_cast<std::string*>(userdata);
    out->append(ptr, size * nmemb);
    return size * nmemb;
}

// --------------------------------------------------------------------------
OllamaClient::OllamaClient(const std::string& host)
    : host_(host),
      chat_endpoint_(host + "/api/chat"),
      tags_endpoint_(host + "/api/tags")
{
    curl_global_init(CURL_GLOBAL_DEFAULT);
    refresh();
}

bool OllamaClient::refresh() {
    std::lock_guard<std::mutex> lock(mutex_);
    available_ = ping();
    if (available_) {
        models_ = fetch_models();
        if (!models_.empty()) {
            if (!current_model_ || 
                std::find(models_.begin(), models_.end(), *current_model_) == models_.end()) {
                current_model_ = models_[0];
            }
        } else {
            current_model_.reset();
        }
    } else {
        models_.clear();
        current_model_.reset();
    }
    return available_;
}

bool OllamaClient::is_connected() const {
    // lightweight re-check
    return available_;
}

bool OllamaClient::ping() {
    CURL* curl = curl_easy_init();
    if (!curl) {
        last_error_ = "Failed to init curl";
        return false;
    }

    std::string response;
    curl_easy_setopt(curl, CURLOPT_URL, tags_endpoint_.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_to_string);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 3L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 2L);

    CURLcode res = curl_easy_perform(curl);
    long http_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        last_error_ = curl_easy_strerror(res);
        return false;
    }
    if (http_code != 200) {
        last_error_ = "HTTP " + std::to_string(http_code);
        return false;
    }
    last_error_.clear();
    return true;
}

std::vector<std::string> OllamaClient::fetch_models() {
    CURL* curl = curl_easy_init();
    if (!curl) return {};

    std::string response;
    curl_easy_setopt(curl, CURLOPT_URL, tags_endpoint_.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_to_string);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 5L);

    CURLcode res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        last_error_ = curl_easy_strerror(res);
        return {};
    }

    std::vector<std::string> models;
    try {
        auto j = json::parse(response);
        if (j.contains("models") && j["models"].is_array()) {
            for (const auto& m : j["models"]) {
                std::string name;
                if (m.contains("name") && m["name"].is_string())
                    name = m["name"].get<std::string>();
                else if (m.contains("model") && m["model"].is_string())
                    name = m["model"].get<std::string>();
                if (!name.empty())
                    models.push_back(name);
            }
        }
    } catch (const std::exception& e) {
        last_error_ = std::string("JSON parse error: ") + e.what();
    }
    return models;
}

std::vector<std::string> OllamaClient::list_models() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return models_;
}

std::optional<std::string> OllamaClient::current_model() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_model_;
}

bool OllamaClient::set_model(const std::string& model) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (std::find(models_.begin(), models_.end(), model) != models_.end()) {
        current_model_ = model;
        return true;
    }
    return false;
}

// Streaming write callback – called as data arrives
size_t OllamaClient::stream_callback(char* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* ctx = static_cast<StreamContext*>(userdata);
    size_t total = size * nmemb;
    ctx->buffer.append(ptr, total);

    // Process complete lines (Ollama sends NDJSON)
    size_t pos;
    while ((pos = ctx->buffer.find('\n')) != std::string::npos) {
        std::string line = ctx->buffer.substr(0, pos);
        ctx->buffer.erase(0, pos + 1);

        if (line.empty()) continue;

        try {
            auto obj = json::parse(line);

            if (obj.contains("error")) {
                std::string err = obj["error"].is_string()
                    ? obj["error"].get<std::string>()
                    : obj["error"].dump();
                ctx->callback("error", err);
                ctx->had_error = true;
                return total; // still consume
            }

            if (obj.contains("message") && obj["message"].is_object()) {
                auto& msg = obj["message"];
                if (msg.contains("content") && msg["content"].is_string()) {
                    std::string delta = msg["content"].get<std::string>();
                    if (!delta.empty()) {
                        ctx->full_response += delta;
                        ctx->callback("chunk", ctx->full_response);
                    }
                }
            }

            if (obj.contains("done") && obj["done"].get<bool>()) {
                // stream finished
            }
        } catch (const json::parse_error&) {
            // incomplete or garbage line – ignore
        }
    }
    return total;
}

void OllamaClient::generate_stream(const std::string& prompt,
                                   StreamCallback callback,
                                   double temperature,
                                   const std::string& system_prompt)
{
    if (!is_connected()) {
        // try one refresh
        if (!refresh()) {
            callback("error", "Ollama not reachable at " + host_ +
                              ". Start it with: ollama serve");
            return;
        }
    }

    std::string model;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!current_model_) {
            callback("error", "No Ollama model selected. Pull one: ollama pull llama3.2");
            return;
        }
        model = *current_model_;
    }

    // Build messages
    json messages = json::array();
    if (!system_prompt.empty()) {
        messages.push_back({{"role", "system"}, {"content", system_prompt}});
    }
    messages.push_back({{"role", "user"}, {"content", prompt}});

    json payload = {
        {"model", model},
        {"messages", messages},
        {"stream", true},
        {"options", {{"temperature", temperature}}}
    };

    std::string payload_str = payload.dump();

    CURL* curl = curl_easy_init();
    if (!curl) {
        callback("error", "Failed to init curl");
        return;
    }

    StreamContext ctx;
    ctx.callback = callback;

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");

    curl_easy_setopt(curl, CURLOPT_URL, chat_endpoint_.c_str());
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, payload_str.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, stream_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &ctx);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 600L);          // long timeout for generation
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);

    CURLcode res = curl_easy_perform(curl);

    long http_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        callback("error", std::string("Connection error: ") + curl_easy_strerror(res));
        return;
    }

    if (http_code >= 400) {
        callback("error", "Ollama HTTP " + std::to_string(http_code));
        return;
    }

    if (!ctx.had_error) {
        if (!ctx.full_response.empty()) {
            callback("complete", ctx.full_response);
        } else {
            callback("error", "Empty response from Ollama");
        }
    }
}

} // namespace rage
