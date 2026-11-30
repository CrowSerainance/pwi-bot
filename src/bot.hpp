#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "config.hpp"
#include "input.hpp"
#include "memory.hpp"
#include "trivia.hpp"

struct BotTelemetry {
    bool has_window = false;
    bool has_memory = false;
    bool running = false;
    bool paused = false;
    bool sweeping_loot = false;
    bool target_is_32bit = false;
    DWORD pid = 0;
    std::string module_name;
    unsigned int session_kills = 0;
    unsigned int session_cycles = 0;
    long long uptime_sec = 0;
    CharacterStats stats;
};

class PWIBot {
public:
    explicit PWIBot(BotConfig config);
    ~PWIBot();

    PWIBot(const PWIBot&) = delete;
    PWIBot& operator=(const PWIBot&) = delete;

    bool attach();
    void update_config(BotConfig config);
    BotConfig config() const;

    bool has_window() const;
    bool has_memory() const;
    bool is_attached() const;
    bool is_running() const { return running_.load(); }
    bool is_paused() const { return paused_.load(); }

    // Blocking (CLI) execution
    void run_auto_farm();
    void run_loot_sweep_test();
    void monitor_character_stats();
    void manage_moblist();
    void run_trivia_console();

    // Non-blocking (GUI) execution
    bool start_auto_farm_async();
    bool start_loot_sweep_async();
    void toggle_pause();
    void stop();
    void wait_worker();

    BotTelemetry telemetry() const;
    std::optional<TriviaResult> solve_trivia(const std::string& text) const;
    void print_active_settings() const;
    void print_stats(const CharacterStats& s) const;
    unsigned int total_kills() const { return total_kills_.load(); }

private:
    void run_macro_farm();
    bool collect_loot();
    bool smart_sleep(int ms);
    bool poll_controls();
    void check_consumables(const CharacterStats& s) const;
    void alert_beep(int count, DWORD freq = 432, DWORD dur_ms = 200) const;

    mutable std::mutex state_mutex_;
    BotConfig config_;
    GameMemory memory_;
    InputController input_;
    TriviaSolver trivia_;

    std::atomic<bool> running_{false};
    std::atomic<bool> paused_{false};
    std::atomic<bool> sweeping_loot_{false};
    bool pause_key_was_down_ = false;

    std::atomic<unsigned int> total_kills_{0};
    std::atomic<unsigned int> total_cycles_{0};
    std::chrono::steady_clock::time_point session_start_{};
    std::vector<uint32_t> moblist_;
    std::thread worker_;
};
