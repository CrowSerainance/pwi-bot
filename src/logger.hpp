#pragma once

#include <functional>
#include <string>

namespace logger {

enum class Level {
    Info,
    Success,
    Cyan,
    Purple,
    Warn,
    Error
};

using LogSink = std::function<void(Level level, const std::string& timestamp, const std::string& message)>;

std::string current_timestamp();
void set_sink(LogSink sink);
void set_console_enabled(bool enabled);

void info(const std::string& msg);
void success(const std::string& msg);
void cyan(const std::string& msg);
void purple(const std::string& msg);
void warn(const std::string& msg);
void error(const std::string& msg);

} // namespace logger
