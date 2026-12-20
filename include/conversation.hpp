#pragma once

#include <string>
#include <vector>
#include <optional>
#include <nlohmann/json.hpp>

namespace rage {

struct Message {
    std::string role;      // "user", "assistant", "system"
    std::string content;
    std::string timestamp;
};

struct Conversation {
    std::string id;
    std::string title;
    std::string created;
    std::string updated;
    std::vector<Message> messages;
};

class ConversationManager {
public:
    ConversationManager();

    std::string create(const std::string& title = "New Chat");
    bool save(const Conversation& conv);
    std::optional<Conversation> load(const std::string& id);
    bool remove(const std::string& id);
    std::vector<Conversation> list() const;

    // Helpers
    static std::string new_id();

private:
    std::string path_for(const std::string& id) const;
    std::string storage_dir_;
};

// JSON serialization
void to_json(nlohmann::json& j, const Message& m);
void from_json(const nlohmann::json& j, Message& m);
void to_json(nlohmann::json& j, const Conversation& c);
void from_json(const nlohmann::json& j, Conversation& c);

} // namespace rage
