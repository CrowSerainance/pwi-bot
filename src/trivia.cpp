#include "trivia.hpp"
#include "tinyexpr.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

TriviaSolver::TriviaSolver(std::string trigger_substring)
    : trigger_(std::move(trigger_substring)) {}

std::optional<TriviaResult> TriviaSolver::solve_message(const std::string& message, bool require_trigger) const {
    if (require_trigger) {
        if (!trigger_.empty() && message.find(trigger_) == std::string::npos) {
            return std::nullopt;
        }
        if (message.find('?') == std::string::npos) {
            return std::nullopt;
        }
    }

    const size_t first_digit = message.find_first_of("0123456789(");
    if (first_digit == std::string::npos) {
        return std::nullopt;
    }

    std::string expr;
    expr.reserve(message.size() - first_digit);
    for (size_t i = first_digit; i < message.size(); ++i) {
        const unsigned char ch = static_cast<unsigned char>(message[i]);
        if (ch == '?') break;
        if (std::isdigit(ch) || ch == '+' || ch == '-' || ch == '*' || ch == '/' ||
            ch == '^' || ch == '(' || ch == ')' || ch == '.') {
            expr.push_back(static_cast<char>(ch));
        } else if (ch == 'x' || ch == 'X') {
            expr.push_back('*');
        } else if (std::isspace(ch)) {
            continue;
        }
    }

    if (expr.empty()) {
        return std::nullopt;
    }

    int err = 0;
    const double val = te_interp(expr.c_str(), &err);
    if (err != 0 || std::isnan(val) || std::isinf(val)) {
        return std::nullopt;
    }

    char buf[64]{};
    if (std::fabs(val - std::round(val)) < 1e-9) {
        std::snprintf(buf, sizeof(buf), "%.0f", std::round(val));
    } else {
        std::snprintf(buf, sizeof(buf), "%.2f", val);
    }

    TriviaResult result;
    result.expression = expr;
    result.numeric_answer = val;
    result.formatted_answer = buf;
    return result;
}
