#include "conversation.hpp"
#include "utils.hpp"

#include <fstream>
#include <algorithm>
#include <random>
#include <sstream>
#include <iostream>

namespace rage {

// ---------- JSON helpers ----------
void to_json(nlohmann::json& j, const Message& m) {
    j = nlohmann::json{
        {"role", m.role},
        {"content", m.content},
        {"timestamp", m.timestamp}
    };
}

void from_json(const nlohmann::json& j, Message& m) {
    m.role = j.value("role", "user");
    m.content = j.value("content", "");
    m.timestamp = j.value("timestamp", "");
}

void to_json(nlohmann::json& j, const Conversation& c) {
    j = nlohmann::json{
        {"id", c.id},
        {"title", c.title},
        {"created", c.created},
        {"updated", c.updated},
        {"messages", c.messages}
    };
}

void from_json(const nlohmann::json& j, Conversation& c) {
    c.id = j.value("id", "");
    c.title = j.value("title", "Untitled");
    c.created = j.value("created", "");
    c.updated = j.value("updated", "");
    c.messages.clear();
    if (j.contains("messages") && j["messages"].is_array()) {
        for (const auto& item : j["messages"]) {
            Message m;
            from_json(item, m);
            c.messages.push_back(m);
        }
    }
}

// ---------- ConversationManager ----------
ConversationManager::ConversationManager() {
    storage_dir_ = storage_path();
    ensure_dirs();
}

std::string ConversationManager::new_id() {
    static std::mt19937 rng{std::random_device{}()};
    static const char* hex = "0123456789abcdef";
    std::string id;
    id.reserve(8);
    for (int i = 0; i < 8; ++i) {
        id += hex[rng() % 16];
    }
    return id;
}

std::string ConversationManager::path_for(const std::string& id) const {
    return storage_dir_ + "/conv_" + id + ".json";
}

std::string ConversationManager::create(const std::string& title) {
    Conversation conv;
    conv.id = new_id();
    conv.title = title.empty() ? "New Chat" : title;
    conv.created = iso_timestamp();
    conv.updated = conv.created;
    save(conv);
    return conv.id;
}

bool ConversationManager::save(const Conversation& conv) {
    try {
        Conversation c = conv;
        c.updated = iso_timestamp();
        nlohmann::json j = c;
        std::ofstream ofs(path_for(c.id));
        if (!ofs) return false;
        ofs << j.dump(2);
        return true;
    } catch (const std::exception& e) {
        std::cerr << color::RED << "[conv] save failed: " << e.what()
                  << color::RESET << "\n";
        return false;
    }
}

std::optional<Conversation> ConversationManager::load(const std::string& id) {
    try {
        std::ifstream ifs(path_for(id));
        if (!ifs) return std::nullopt;
        nlohmann::json j;
        ifs >> j;
        Conversation c;
        from_json(j, c);
        return c;
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

bool ConversationManager::remove(const std::string& id) {
    try {
        return fs::remove(path_for(id));
    } catch (...) {
        return false;
    }
}

std::vector<Conversation> ConversationManager::list() const {
    std::vector<Conversation> out;
    try {
        for (const auto& entry : fs::directory_iterator(storage_dir_)) {
            if (!entry.is_regular_file()) continue;
            auto name = entry.path().filename().string();
            if (name.rfind("conv_", 0) != 0 || name.size() < 10) continue;
            if (entry.path().extension() != ".json") continue;

            std::ifstream ifs(entry.path());
            if (!ifs) continue;
            try {
                nlohmann::json j;
                ifs >> j;
                Conversation c;
                from_json(j, c);
                out.push_back(c);
            } catch (...) {
                continue;
            }
        }
    } catch (...) {}

    // newest first
    std::sort(out.begin(), out.end(),
              [](const Conversation& a, const Conversation& b) {
                  return a.updated > b.updated;
              });
    return out;
}

} // namespace rage
