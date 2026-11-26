#include "logger.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <ctime>
#include <iostream>
#include <mutex>

namespace logger {

namespace {

std::mutex g_log_mutex;

void log_with_color(const std::string& prefix, const std::string& msg, WORD attrib) {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    bool has_console = (hConsole != INVALID_HANDLE_VALUE && GetConsoleScreenBufferInfo(hConsole, &csbi));

    if (has_console) {
        SetConsoleTextAttribute(hConsole, attrib);
    }
    std::cout << "[" << current_timestamp() << "] " << prefix << msg << "\n";
    if (has_console) {
        SetConsoleTextAttribute(hConsole, csbi.wAttributes);
    }
}

} // namespace

std::string current_timestamp() {
    std::time_t now = std::time(nullptr);
    std::tm tm_local{};
    localtime_s(&tm_local, &now);
    char buf[32]{};
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm_local);
    return std::string(buf);
}

void info(const std::string& msg) {
    log_with_color("INFO: ", msg, 0x07);
}

void success(const std::string& msg) {
    log_with_color("OK:   ", msg, 0x0A);
}

void cyan(const std::string& msg) {
    log_with_color("CHAT: ", msg, 0x0B);
}

void purple(const std::string& msg) {
    log_with_color("STAT: ", msg, 0x0D);
}

void warn(const std::string& msg) {
    log_with_color("WARN: ", msg, 0x0E);
}

void error(const std::string& msg) {
    log_with_color("ERR:  ", msg, 0x0C);
}

} // namespace logger
