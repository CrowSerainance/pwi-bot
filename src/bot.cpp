#include "bot.hpp"
#include "logger.hpp"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

PWIBot::PWIBot(BotConfig config)
    : config_(std::move(config)),
      input_(nullptr, config_.use_post_message, config_.key_hold_ms),
      trivia_(config_.trivia_trigger) {}

bool PWIBot::attach() {
    const bool ok = memory_.attach(config_);
    if (memory_.has_window()) {
        input_.set_window(memory_.window());
        input_.set_mode(config_.use_post_message, config_.key_hold_ms);
    }
    return ok;
}

void PWIBot::stop() {
    running_.store(false);
}

void PWIBot::alert_beep(int count, DWORD freq, DWORD dur_ms) const {
    if (!config_.enable_beep) return;
    for (int i = 0; i < count; ++i) {
        Beep(freq, dur_ms);
    }
}

void PWIBot::print_stats(const CharacterStats& s) const {
    std::ostringstream oss;
    oss << "HP: " << s.hp << "/" << s.max_hp << " (" << s.hp_percent() << "%)"
        << " | MP: " << s.mp << "/" << s.max_mp << " (" << s.mp_percent() << "%)"
        << " | LVL: " << s.level
        << " | Target: 0x" << std::hex << s.target_id << std::dec
        << " | Money: " << s.money
        << " | Exp: " << s.exp
        << " | XYZ: (" << std::fixed << std::setprecision(2)
        << s.position.x << ", " << s.position.y << ", " << s.position.z << ")";
    logger::purple(oss.str());
}

void PWIBot::collect_loot() const {
    logger::info("Collecting loot (" + std::to_string(config_.loot_iterations) + "x)...");
    for (int i = 0; i < config_.loot_iterations; ++i) {
        input_.tap_key(static_cast<BYTE>(config_.key_loot));
        Sleep(static_cast<DWORD>(config_.common_delay_ms));
    }
}

void PWIBot::check_consumables(const CharacterStats& s) const {
    if (config_.auto_heal && s.max_hp > 0 && s.hp_percent() <= config_.heal_threshold_pct) {
        logger::warn("HP low (" + std::to_string(s.hp_percent()) + "%), pressing heal hotkey.");
        input_.tap_key(static_cast<BYTE>(config_.key_heal_pot));
    }
    if (config_.auto_mana && s.max_mp > 0 && s.mp_percent() <= config_.mana_threshold_pct) {
        logger::warn("MP low (" + std::to_string(s.mp_percent()) + "%), pressing mana hotkey.");
        input_.tap_key(static_cast<BYTE>(config_.key_mana_pot));
    }
}

void PWIBot::run_macro_farm() {
    logger::success("Auto-Farm started in Window-Only (Macro) Mode. Hold END to stop.");
    logger::info("Cycle: TAB -> " + std::to_string(config_.macro_attack_hits) +
                 "x F1 -> " + std::to_string(config_.loot_iterations) + "x F8.");
    running_.store(true);
    unsigned int cycles = 0;

    while (running_.load() && memory_.has_window()) {
        if ((GetAsyncKeyState(config_.key_stop) & 0x8000) != 0) {
            logger::warn("Stop hotkey pressed. Halting Macro Auto-Farm.");
            running_.store(false);
            break;
        }

        // Target next nearby mob
        input_.tap_key(static_cast<BYTE>(config_.key_target));
        Sleep(static_cast<DWORD>(config_.common_delay_ms));

        // Attack cycle
        const int hits = config_.macro_attack_hits > 0 ? config_.macro_attack_hits : 6;
        for (int i = 0; i < hits && running_.load(); ++i) {
            if ((GetAsyncKeyState(config_.key_stop) & 0x8000) != 0) {
                running_.store(false);
                break;
            }
            input_.tap_key(static_cast<BYTE>(config_.key_attack));
            Sleep(static_cast<DWORD>(config_.common_delay_ms));
        }

        if (!running_.load()) break;

        // Collect loot
        collect_loot();

        ++cycles;
        logger::info("Macro cycle #" + std::to_string(cycles) + " completed.");
        if (config_.kill_milestone > 0 && (cycles % static_cast<unsigned int>(config_.kill_milestone)) == 0) {
            logger::purple("Milestone: " + std::to_string(cycles) + " macro cycles completed!");
            alert_beep(1, 528, 150);
        }
    }

    if (!memory_.has_window()) {
        logger::warn("Game window closed. Stopping Macro Auto-Farm.");
    }
    logger::info("Macro Auto-Farm stopped after " + std::to_string(cycles) + " cycles.");
}

void PWIBot::run_auto_farm() {
    if (!has_window()) {
        logger::error("Cannot start Auto-Farm: Perfect World window not found. Select Option 5 to attach.");
        return;
    }

    if (!has_memory()) {
        if (config_.allow_macro_fallback) {
            run_macro_farm();
        } else {
            logger::error("Memory offsets unresolved and allow_macro_fallback=false in config.ini.");
        }
        return;
    }

    logger::success("Auto-Farm started in Full Memory Mode. Hold END (or configured stop key) to stop.");
    running_.store(true);

    while (running_.load()) {
        if ((GetAsyncKeyState(config_.key_stop) & 0x8000) != 0) {
            logger::warn("Stop hotkey pressed. Halting Auto-Farm.");
            running_.store(false);
            break;
        }

        const CharacterStats stats = memory_.read_stats(config_.offsets);

        // Death safety check (from PwK-main)
        if (config_.stop_on_death && stats.max_hp > 0 && stats.hp < 1) {
            logger::error("Character died! Stopping Auto-Farm.");
            alert_beep(3, 432, 200);
            running_.store(false);
            break;
        }

        check_consumables(stats);

        // Acquire target via TAB (from pwbot2_64-main)
        if (memory_.read_target(config_.offsets) == 0) {
            input_.tap_key(static_cast<BYTE>(config_.key_target));
            Sleep(static_cast<DWORD>(config_.common_delay_ms));
        }

        uint32_t target = memory_.read_target(config_.offsets);
        if (target == 0) {
            Sleep(250);
            continue;
        }

        std::ostringstream tgt_msg;
        tgt_msg << "Engaging target 0x" << std::hex << target;
        logger::info(tgt_msg.str());

        const auto engage_start = std::chrono::steady_clock::now();
        bool stuck = false;

        while (running_.load() && memory_.read_target(config_.offsets) != 0) {
            if ((GetAsyncKeyState(config_.key_stop) & 0x8000) != 0) {
                running_.store(false);
                break;
            }

            const CharacterStats live = memory_.read_stats(config_.offsets);
            if (config_.stop_on_death && live.max_hp > 0 && live.hp < 1) {
                logger::error("Character died during combat! Stopping Auto-Farm.");
                alert_beep(3, 432, 200);
                running_.store(false);
                break;
            }
            check_consumables(live);

            input_.tap_key(static_cast<BYTE>(config_.key_attack));
            Sleep(static_cast<DWORD>(config_.common_delay_ms));

            // Stuck timeout recovery (from PwK-main)
            const auto elapsed_sec = std::chrono::duration_cast<std::chrono::seconds>(
                                         std::chrono::steady_clock::now() - engage_start)
                                         .count();
            if (config_.stuck_timeout_sec > 0 && elapsed_sec >= config_.stuck_timeout_sec) {
                logger::warn("Stuck on target for >" + std::to_string(config_.stuck_timeout_sec) +
                             "s. Executing unstuck maneuver (W/D/A)...");
                input_.perform_unstuck_maneuver();
                stuck = true;
                break;
            }
        }

        if (!running_.load()) break;
        if (stuck) continue;

        ++total_kills_;
        logger::success("Mob defeated. Total kills: " + std::to_string(total_kills_));

        if (config_.kill_milestone > 0 && (total_kills_ % static_cast<unsigned int>(config_.kill_milestone)) == 0) {
            logger::purple("Milestone reached: " + std::to_string(total_kills_) + " monsters killed!");
            alert_beep(1, 528, 150);
        }

        collect_loot();
        print_stats(memory_.read_stats(config_.offsets));
    }

    logger::info("Auto-Farm stopped. Session kills: " + std::to_string(total_kills_));
}

void PWIBot::monitor_character_stats() {
    if (!has_memory()) {
        logger::error("Live Character Stats require resolved [offsets] in config.ini for your server.");
        return;
    }

    logger::info("Live stats monitor running (1s interval). Hold END to return to menu.");
    while ((GetAsyncKeyState(config_.key_stop) & 0x8000) == 0) {
        print_stats(memory_.read_stats(config_.offsets));
        Sleep(1000);
    }
}

void PWIBot::manage_moblist() {
    std::ifstream in(config_.moblist_file, std::ios::binary | std::ios::ate);
    moblist_.clear();

    if (in.is_open()) {
        const std::streamsize size = in.tellg();
        if (size > 0 && (size % static_cast<std::streamsize>(sizeof(uint32_t))) == 0) {
            in.seekg(0, std::ios::beg);
            moblist_.resize(static_cast<size_t>(size / sizeof(uint32_t)));
            in.read(reinterpret_cast<char*>(moblist_.data()), size);
            logger::success("Loaded " + std::to_string(moblist_.size()) + " targets from " + config_.moblist_file);
            for (size_t i = 0; i < moblist_.size(); ++i) {
                std::ostringstream oss;
                oss << "  [" << (i + 1) << "] 0x" << std::hex << moblist_[i];
                logger::info(oss.str());
            }
            return;
        }
    }

    if (!has_memory()) {
        logger::warn("No existing " + config_.moblist_file +
                     " and memory offsets are not resolved to record target IDs.");
        return;
    }

    logger::info("Recording 5 distinct targets from game client into " + config_.moblist_file + "...");
    uint32_t prev = 0;
    while (moblist_.size() < 5) {
        if ((GetAsyncKeyState(config_.key_stop) & 0x8000) != 0) {
            logger::warn("Moblist recording cancelled.");
            return;
        }
        const uint32_t cur = memory_.read_target(config_.offsets);
        if (cur != 0 && cur != prev) {
            moblist_.push_back(cur);
            prev = cur;
            std::ostringstream oss;
            oss << "Recorded target " << moblist_.size() << "/5: 0x" << std::hex << cur;
            logger::success(oss.str());
        }
        Sleep(300);
    }

    std::ofstream out(config_.moblist_file, std::ios::binary | std::ios::trunc);
    if (out.is_open()) {
        out.write(reinterpret_cast<const char*>(moblist_.data()),
                  static_cast<std::streamsize>(moblist_.size() * sizeof(uint32_t)));
        logger::success("Saved moblist to " + config_.moblist_file);
    } else {
        logger::error("Failed to write " + config_.moblist_file);
    }
}

void PWIBot::run_trivia_console() {
    logger::cyan("Anti-Bot Math Trivia Solver (powered by tinyexpr from PwK-main).");
    logger::info("Enter a trivia prompt or math expression (empty line to return):");

    std::string line;
    std::cin.ignore(1024, '\n');
    while (true) {
        std::cout << "trivia> ";
        if (!std::getline(std::cin, line) || line.empty()) {
            break;
        }
        const auto res = trivia_.solve_message(line, false);
        if (res.has_value()) {
            logger::success("Expression: " + res->expression + " = " + res->formatted_answer);
            alert_beep(1, 432, 180);
        } else {
            logger::warn("Could not parse a valid math expression from input.");
        }
    }
}
