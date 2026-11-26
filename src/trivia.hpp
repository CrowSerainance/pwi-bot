#pragma once

#include <optional>
#include <string>

struct TriviaResult {
    std::string expression;
    double numeric_answer = 0.0;
    std::string formatted_answer;
};

class TriviaSolver {
public:
    explicit TriviaSolver(std::string trigger_substring = "uanto");

    // Extracts and evaluates a math expression from a chat message or raw expression.
    // If require_trigger is true, checks for the configured trigger phrase and '?'.
    std::optional<TriviaResult> solve_message(const std::string& message, bool require_trigger = false) const;

private:
    std::string trigger_;
};
