#pragma once

#include <string>
#include <vector>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cstdlib>

namespace fs = std::filesystem;

namespace rage {

// ANSI color codes for terminal
namespace color {
    constexpr const char* RESET   = "\033[0m";
    constexpr const char* BOLD    = "\033[1m";
    constexpr const char* DIM     = "\033[2m";
    constexpr const char* RED     = "\033[31m";
    constexpr const char* GREEN   = "\033[32m";
    constexpr const char* YELLOW  = "\033[33m";
    constexpr const char* BLUE    = "\033[34m";
    constexpr const char* MAGENTA = "\033[35m";
    constexpr const char* CYAN    = "\033[36m";
    constexpr const char* WHITE   = "\033[37m";
    constexpr const char* BG_BLUE = "\033[44m";
}

inline std::string timestamp() {
    auto now = std::chrono::system_clock::now();
    auto t = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
    localtime_r(&t, &tm);
    std::ostringstream oss;
    oss << std::put_time(&tm, "%H:%M:%S");
    return oss.str();
}

inline std::string iso_timestamp() {
    auto now = std::chrono::system_clock::now();
    auto t = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
    localtime_r(&t, &tm);
    std::ostringstream oss;
    oss << std::put_time(&tm, "%Y-%m-%dT%H:%M:%S");
    return oss.str();
}

inline std::string home_dir() {
    const char* home = std::getenv("HOME");
    if (home) return std::string(home);
    return ".";
}

inline std::string storage_path() {
    return home_dir() + "/rage_chat_history";
}

inline void ensure_dirs() {
    try {
        fs::create_directories(storage_path());
    } catch (const std::exception& e) {
        std::cerr << color::RED << "[error] Failed to create storage dir: "
                  << e.what() << color::RESET << "\n";
    }
}

inline std::string trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

inline std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> lines;
    std::istringstream iss(text);
    std::string line;
    while (std::getline(iss, line)) {
        lines.push_back(line);
    }
    return lines;
}

inline void print_header() {
    std::cout << color::BLUE << color::BOLD
              << "==============================================================\n"
              << "  RAGE AI  •  Ollama Chat Client (C++ Linux Edition)\n"
              << "==============================================================\n"
              << color::RESET;
}

inline void print_help() {
    std::cout << color::CYAN << "\nCommands:\n" << color::RESET
              << "  /help              Show this help\n"
              << "  /models            List available Ollama models\n"
              << "  /model <name>      Switch model\n"
              << "  /temp <0.0-2.0>    Set temperature\n"
              << "  /new               Start new conversation\n"
              << "  /list              List saved conversations\n"
              << "  /load <id>         Load a conversation\n"
              << "  /save              Save current conversation\n"
              << "  /clear             Clear current chat display\n"
              << "  /history           Show current conversation messages\n"
              << "  /status            Show connection & settings status\n"
              << "  /quit  or  /exit   Exit the program\n"
              << "\n"
              << "Just type a message and press Enter to chat.\n"
              << "Empty line does nothing. Ctrl+C also exits.\n\n";
}

} // namespace rage
