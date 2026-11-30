#include "logger.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <ctime>
#include <iostream>
#include <mutex>

namespace logger {

namespace {

std::mutex g_log_mutex;
LogSink g_sink;
bool g_console_enabled = true;

void emit(Level level, const std::string& prefix, const std::string& msg, WORD attrib) {
    const std::string ts = current_timestamp();
    LogSink sink_copy;
    {
        std::lock_guard<std::mutex> lock(g_log_mutex);
        sink_copy = g_sink;
        if (g_console_enabled) {
            HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
            CONSOLE_SCREEN_BUFFER_INFO csbi{};
            bool has_console = (hConsole != INVALID_HANDLE_VALUE && GetConsoleScreenBufferInfo(hConsole, &csbi));

            if (has_console) {
                SetConsoleTextAttribute(hConsole, attrib);
            }
            std::fprintf(stdout, "[%s] %s%s\n", ts.c_str(), prefix.c_str(), msg.c_str());
            std::fflush(stdout);
            if (has_console) {
                SetConsoleTextAttribute(hConsole, csbi.wAttributes);
            }
        }
    }
    if (sink_copy) {
        sink_copy(level, ts, msg);
    }
}

} // namespace

std::string current_timestamp() {
    std::time_t now = std::time(nullptr);
    std::tm tm_local{};
    localtime_s(&tm_local, &now);
    char buf[32]{};
    std::strftime(buf, sizeof(buf), "%H:%M:%S", &tm_local);
    return std::string(buf);
}

void set_sink(LogSink sink) {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    g_sink = std::move(sink);
}

void set_console_enabled(bool enabled) {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    g_console_enabled = enabled;
}

void info(const std::string& msg) {
    emit(Level::Info, "INFO: ", msg, 0x07);
}

void success(const std::string& msg) {
    emit(Level::Success, "OK:   ", msg, 0x0A);
}

void cyan(const std::string& msg) {
    emit(Level::Cyan, "LOOT: ", msg, 0x0B);
}

void purple(const std::string& msg) {
    emit(Level::Purple, "STAT: ", msg, 0x0D);
}

void warn(const std::string& msg) {
    emit(Level::Warn, "WARN: ", msg, 0x0E);
}

void error(const std::string& msg) {
    emit(Level::Error, "ERR:  ", msg, 0x0C);
}

} // namespace logger
