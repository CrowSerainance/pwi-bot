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
    void update_config(BotConfig config);
    const BotConfig& config() const { return config_; }

    bool has_window() const { return memory_.has_window(); }
    bool has_memory() const { return memory_.has_memory(); }
    bool is_attached() const { return memory_.has_memory() || (config_.allow_macro_fallback && memory_.has_window()); }

    void run_auto_farm();
    void stop();
    void monitor_character_stats();
    void manage_moblist();
    void run_trivia_console();
    void run_loot_sweep_test();
    void print_active_settings() const;

    void print_stats(const CharacterStats& s) const;
    unsigned int total_kills() const { return total_kills_; }

private:
    void run_macro_farm();
    bool collect_loot();
    bool smart_sleep(int ms);
    bool poll_controls();
    void check_consumables(const CharacterStats& s) const;
    void alert_beep(int count, DWORD freq = 432, DWORD dur_ms = 200) const;

    BotConfig config_;
    GameMemory memory_;
    InputController input_;
    TriviaSolver trivia_;
    std::atomic<bool> running_{false};
    bool paused_ = false;
    bool pause_key_was_down_ = false;
    unsigned int total_kills_ = 0;
    std::vector<uint32_t> moblist_;
};
