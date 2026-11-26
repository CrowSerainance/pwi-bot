#pragma once

#include <atomic>
#include <cstdint>
#include <vector>

#include "config.hpp"
#include "input.hpp"
#include "memory.hpp"
#include "trivia.hpp"

class PWIBot {
public:
    explicit PWIBot(BotConfig config);

    bool attach();
    bool is_attached() const { return memory_.is_attached(); }

    void run_auto_farm();
    void stop();
    void monitor_character_stats();
    void manage_moblist();
    void run_trivia_console();

    void print_stats(const CharacterStats& s) const;
    unsigned int total_kills() const { return total_kills_; }

private:
    void collect_loot() const;
    void check_consumables(const CharacterStats& s) const;
    void alert_beep(int count, DWORD freq = 432, DWORD dur_ms = 200) const;

    BotConfig config_;
    GameMemory memory_;
    InputController input_;
    TriviaSolver trivia_;
    std::atomic<bool> running_{false};
    unsigned int total_kills_ = 0;
    std::vector<uint32_t> moblist_;
};
