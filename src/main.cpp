#include "ollama_client.hpp"
#include "conversation.hpp"
#include "utils.hpp"

#ifdef RAGE_HAS_GUI
#include "gui/mainwindow.hpp"
#include <QApplication>
#endif

#include <iostream>
#include <string>
#include <vector>
#include <atomic>
#include <csignal>
#include <algorithm>
#include <iomanip>

using namespace rage;

static std::atomic<bool> g_running{true};

void signal_handler(int) {
    g_running = false;
    std::cout << "\n";
}

// ============================================================================
// Console mode (always available)
// ============================================================================
class RageConsoleApp {
public:
    RageConsoleApp()
        : ollama_("http://localhost:11434"), temperature_(0.7)
    {
        ensure_dirs();
        current_id_ = conv_mgr_.create();
        auto conv = conv_mgr_.load(current_id_);
        if (conv) current_ = *conv;
    }

    void run() {
        print_header();
        std::cout << color::DIM << "Ollama host: " << ollama_.host() << color::RESET << "\n";
        if (ollama_.is_connected()) {
            auto models = ollama_.list_models();
            std::cout << color::GREEN << "Connected. " << models.size()
                      << " model(s) available." << color::RESET << "\n";
            if (auto m = ollama_.current_model())
                std::cout << "Current model: " << color::BOLD << *m << color::RESET << "\n";
        } else {
            std::cout << color::RED << "Ollama not reachable. Start: ollama serve"
                      << color::RESET << "\n";
        }
        print_help();

        while (g_running) {
            std::cout << color::CYAN << "you> " << color::RESET;
            std::cout.flush();
            std::string line;
            if (!std::getline(std::cin, line)) break;
            if (!g_running) break;
            line = trim(line);
            if (line.empty()) continue;
            if (line[0] == '/') handle_command(line);
            else handle_chat(line);
        }
        if (!current_.messages.empty()) {
            conv_mgr_.save(current_);
            std::cout << color::DIM << "Conversation saved.\n" << color::RESET;
        }
        std::cout << color::BLUE << "Goodbye.\n" << color::RESET;
    }

private:
    void handle_command(const std::string& line) {
        auto parts = split_cmd(line);
        if (parts.empty()) return;
        std::string cmd = parts[0];
        std::transform(cmd.begin(), cmd.end(), cmd.begin(), ::tolower);

        if (cmd == "/help" || cmd == "/h") print_help();
        else if (cmd == "/quit" || cmd == "/exit" || cmd == "/q") g_running = false;
        else if (cmd == "/models") {
            ollama_.refresh();
            auto models = ollama_.list_models();
            if (models.empty()) {
                std::cout << color::YELLOW << "No models. Pull one: ollama pull llama3.2\n" << color::RESET;
                return;
            }
            auto current = ollama_.current_model();
            for (auto& m : models) {
                bool is_cur = current && *current == m;
                std::cout << (is_cur ? std::string(color::GREEN) + "  * " : std::string("    ")) << m
                          << (is_cur ? "  (current)" : "") << color::RESET << "\n";
            }
        }
        else if (cmd == "/model" && parts.size() >= 2) {
            if (ollama_.set_model(parts[1]))
                std::cout << color::GREEN << "Model set to: " << parts[1] << color::RESET << "\n";
            else
                std::cout << color::RED << "Model not found\n" << color::RESET;
        }
        else if (cmd == "/temp") {
            if (parts.size() < 2) {
                std::cout << "Temperature: " << temperature_ << "\n";
                return;
            }
            try {
                double t = std::stod(parts[1]);
                if (t >= 0.0 && t <= 2.0) {
                    temperature_ = t;
                    std::cout << color::GREEN << "Temperature = " << t << color::RESET << "\n";
                }
            } catch (...) {}
        }
        else if (cmd == "/new") {
            if (!current_.messages.empty()) conv_mgr_.save(current_);
            current_id_ = conv_mgr_.create();
            auto conv = conv_mgr_.load(current_id_);
            if (conv) current_ = *conv;
            std::cout << color::GREEN << "New conversation (" << current_id_ << ")\n" << color::RESET;
        }
        else if (cmd == "/list") {
            for (auto& c : conv_mgr_.list()) {
                std::cout << "  " << c.id << "  " << c.title
                          << "  (" << c.messages.size() << " msgs)\n";
            }
        }
        else if (cmd == "/status") {
            ollama_.refresh();
            std::cout << "Connected: " << (ollama_.is_connected() ? "yes" : "no") << "\n";
            if (auto m = ollama_.current_model()) std::cout << "Model: " << *m << "\n";
            std::cout << "Temp: " << temperature_ << "\n";
        }
        else if (cmd == "/history") {
            for (auto& m : current_.messages) {
                std::cout << "[" << m.role << "] " << m.content.substr(0, 100) << "\n";
            }
        }
        else {
            std::cout << color::YELLOW << "Unknown. Type /help\n" << color::RESET;
        }
    }

    void handle_chat(const std::string& prompt) {
        if (!ollama_.is_connected() && !ollama_.refresh()) {
            std::cout << color::RED << "Ollama offline\n" << color::RESET;
            return;
        }
        Message user_msg{"user", prompt, timestamp()};
        current_.messages.push_back(user_msg);

        std::cout << color::GREEN << "AI: " << color::RESET;
        std::string final_response;
        bool got_error = false;

        ollama_.generate_stream(prompt,
            [&](const std::string& event, const std::string& data) {
                if (event == "chunk") {
                    if (data.size() > final_response.size()) {
                        std::cout << data.substr(final_response.size()) << std::flush;
                        final_response = data;
                    }
                } else if (event == "complete") {
                    final_response = data;
                } else if (event == "error") {
                    got_error = true;
                    std::cout << color::RED << "\n[Error] " << data << color::RESET << "\n";
                }
            }, temperature_);

        if (!got_error && !final_response.empty()) {
            std::cout << "\n\n";
            current_.messages.push_back({"assistant", final_response, timestamp()});
            conv_mgr_.save(current_);
        }
    }

    static std::vector<std::string> split_cmd(const std::string& line) {
        std::vector<std::string> parts;
        std::istringstream iss(line);
        std::string tok;
        while (iss >> tok) parts.push_back(tok);
        return parts;
    }

    OllamaClient ollama_;
    ConversationManager conv_mgr_;
    Conversation current_;
    std::string current_id_;
    double temperature_;
};

int main(int argc, char** argv) {
    std::signal(SIGINT, signal_handler);

    bool force_console = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--console" || a == "-c") force_console = true;
        if (a == "--help" || a == "-h") {
            std::cout << "Usage: rage-ai [--console]\n"
                      << "  --console   Force terminal UI even if Qt is available\n";
            return 0;
        }
    }

#ifdef RAGE_HAS_GUI
    if (!force_console) {
        QApplication app(argc, argv);
        app.setApplicationName("RAGE AI");
        app.setOrganizationName("RAGE");
        gui::MainWindow window;
        window.show();
        return app.exec();
    }
#endif

    // Console fallback
    try {
        RageConsoleApp app;
        app.run();
    } catch (const std::exception& e) {
        std::cerr << color::RED << "Fatal: " << e.what() << color::RESET << "\n";
        return 1;
    }
    return 0;
}
