#pragma once

#include <string>

namespace logger {

std::string current_timestamp();

void info(const std::string& msg);
void success(const std::string& msg);
void cyan(const std::string& msg);
void purple(const std::string& msg);
void warn(const std::string& msg);
void error(const std::string& msg);

} // namespace logger
