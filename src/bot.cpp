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
      trivia_(config_.trivia_trigger) {
    input_.set_mode_from_string(config_.input_mode, config_.key_hold_ms);
}

void PWIBot::update_config(BotConfig config) {
    config_ = std::move(config);
    trivia_ = TriviaSolver(config_.trivia_trigger);
    input_.set_mode_from_string(config_.input_mode, config_.key_hold_ms);
    if (memory_.has_window()) {
        input_.set_window(memory_.window());
    }
}

bool PWIBot::attach() {
    const bool ok = memory_.attach(config_);
    if (memory_.has_window()) {
        input_.set_window(memory_.window());
        input_.set_mode_from_string(config_.input_mode, config_.key_hold_ms);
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

bool PWIBot::poll_controls() {
    if ((GetAsyncKeyState(config_.key_stop) & 0x8000) != 0) {
        logger::warn("Stop key (" + BotConfig::vk_name(config_.key_stop) + ") pressed. Halting.");
        running_.store(false);
        return false;
    }

    const bool pause_down = (GetAsyncKeyState(config_.key_pause) & 0x8000) != 0;
    if (pause_down && !pause_key_was_down_) {
        paused_ = !paused_;
        if (paused_) {
            logger::warn("PAUSED — press " + BotConfig::vk_name(config_.key_pause) +
                         " to resume, or " + BotConfig::vk_name(config_.key_stop) + " to stop.");
        } else {
            logger::success("RESUMED.");
        }
    }
    pause_key_was_down_ = pause_down;

    while (paused_ && running_.load()) {
        Sleep(40);
        if ((GetAsyncKeyState(config_.key_stop) & 0x8000) != 0) {
            logger::warn("Stop key pressed while paused. Halting.");
            running_.store(false);
            paused_ = false;
            return false;
        }
        const bool p_down = (GetAsyncKeyState(config_.key_pause) & 0x8000) != 0;
        if (p_down && !pause_key_was_down_) {
            paused_ = false;
            logger::success("RESUMED.");
        }
        pause_key_was_down_ = p_down;
    }

    return running_.load();
}

bool PWIBot::smart_sleep(int ms) {
    if (ms <= 0) return poll_controls();
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (std::chrono::steady_clock::now() < end) {
        if (!poll_controls()) return false;
        Sleep(25);
    }
    return poll_controls();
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

void PWIBot::print_active_settings() const {
    std::ostringstream skills;
    for (size_t i = 0; i < config_.attack_keys.size(); ++i) {
        if (i > 0) skills << ", ";
        skills << BotConfig::vk_name(config_.attack_keys[i]);
    }
    logger::info("Active Settings:");
    logger::info("  Input Mode: " + std::string(input_.mode_label()) +
                 " (hold=" + std::to_string(config_.key_hold_ms) + "ms)");
    logger::info("  Keys: Target=" + BotConfig::vk_name(config_.key_target) +
                 " | Clear=" + BotConfig::vk_name(config_.key_clear_target) +
                 " | Attack=[" + skills.str() + "]" +
                 " | Loot=" + BotConfig::vk_name(config_.key_loot) +
                 " | Pause=" + BotConfig::vk_name(config_.key_pause) +
                 " | Stop=" + BotConfig::vk_name(config_.key_stop));
    logger::info("  Loot Priority: clear_target=" + std::string(config_.clear_target_before_loot ? "true" : "false") +
                 " | pre_delay=" + std::to_string(config_.pre_loot_delay_ms) + "ms" +
                 " | taps=" + std::to_string(config_.loot_iterations) +
                 " @ " + std::to_string(config_.loot_delay_ms) + "ms" +
                 " | post_delay=" + std::to_string(config_.post_loot_delay_ms) + "ms");
    logger::info("  Combat: attack_delay=" + std::to_string(config_.attack_delay_ms) + "ms" +
                 " | macro_hits=" + std::to_string(config_.macro_attack_hits) +
                 " | stuck_timeout=" + std::to_string(config_.stuck_timeout_sec) + "s");
}

bool PWIBot::collect_loot() {
    if (config_.loot_iterations <= 0) return true;

    // 1. Clear any lingering mob target so the character stops chasing nearby mobs and focuses on drops.
    if (config_.clear_target_before_loot) {
        input_.tap_key(static_cast<BYTE>(config_.key_clear_target));
        if (!smart_sleep(150)) return false;
    }

    // 2. Wait for mob death drop animation to land on the ground before pressing Pickup.
    if (config_.pre_loot_delay_ms > 0) {
        if (!smart_sleep(config_.pre_loot_delay_ms)) return false;
    }

    logger::cyan("Loot Priority Phase: pressing " + BotConfig::vk_name(config_.key_loot) +
                 " (" + std::to_string(config_.loot_iterations) + "x @ " +
                 std::to_string(config_.loot_delay_ms) + "ms)...");

    // 3. Patiently tap pickup with enough delay for the character to walk to and pick up each drop.
    for (int i = 0; i < config_.loot_iterations; ++i) {
        if (!poll_controls()) return false;

        // In Full Memory Mode, if a nearby mob accidentally got targeted, clear it before looting.
        if (has_memory() && config_.clear_target_before_loot && memory_.read_target(config_.offsets) != 0) {
            input_.tap_key(static_cast<BYTE>(config_.key_clear_target));
            if (!smart_sleep(100)) return false;
        }

        input_.tap_key(static_cast<BYTE>(config_.key_loot));
        if (!smart_sleep(config_.loot_delay_ms)) return false;
    }

    // 4. Brief settle before returning to TAB targeting.
    if (config_.post_loot_delay_ms > 0) {
        if (!smart_sleep(config_.post_loot_delay_ms)) return false;
    }

    return true;
}

void PWIBot::check_consumables(const CharacterStats& s) const {
    if (config_.auto_heal && s.max_hp > 0 && s.hp_percent() <= config_.heal_threshold_pct) {
        logger::warn("HP low (" + std::to_string(s.hp_percent()) + "%), pressing heal hotkey (" +
                     BotConfig::vk_name(config_.key_heal_pot) + ").");
        input_.tap_key(static_cast<BYTE>(config_.key_heal_pot));
    }
    if (config_.auto_mana && s.max_mp > 0 && s.mp_percent() <= config_.mana_threshold_pct) {
        logger::warn("MP low (" + std::to_string(s.mp_percent()) + "%), pressing mana hotkey (" +
                     BotConfig::vk_name(config_.key_mana_pot) + ").");
        input_.tap_key(static_cast<BYTE>(config_.key_mana_pot));
    }
}

void PWIBot::run_loot_sweep_test() {
    if (!has_window()) {
        logger::error("Cannot test loot: Perfect World window not found. Select Option 5 to attach.");
        return;
    }
    logger::info("Running single Loot Priority test sweep...");
    if (config_.input_mode == "sendinput") {
        logger::warn("input_mode=sendinput: switch focus to Perfect World within 3 seconds...");
        Sleep(3000);
    }
    running_.store(true);
    paused_ = false;
    collect_loot();
    running_.store(false);
    logger::success("Loot test sweep finished. If your character didn't pick up drops, check key_loot or input_mode in config.ini.");
}

void PWIBot::run_macro_farm() {
    logger::success("Auto-Farm started in Window-Only (Macro) Mode.");
    logger::info("Controls: Tap " + BotConfig::vk_name(config_.key_pause) + " to Pause/Resume | Tap " +
                 BotConfig::vk_name(config_.key_stop) + " to Stop.");
    print_active_settings();

    if (config_.input_mode == "sendinput") {
        logger::warn("input_mode=sendinput active: focus the Perfect World window (starting in 3s)...");
        Sleep(3000);
    }

    running_.store(true);
    paused_ = false;
    pause_key_was_down_ = false;
    unsigned int cycles = 0;

    while (running_.load() && memory_.has_window()) {
        if (!poll_controls()) break;

        if (config_.loot_before_first_target) {
            if (!collect_loot()) break;
        }

        // Acquire target via TAB
        input_.tap_key(static_cast<BYTE>(config_.key_target));
        if (!smart_sleep(config_.common_delay_ms)) break;

        // Attack skill rotation
        const int hits = config_.macro_attack_hits > 0 ? config_.macro_attack_hits : 6;
        const size_t skill_count = config_.attack_keys.empty() ? 1 : config_.attack_keys.size();
        for (int i = 0; i < hits && running_.load(); ++i) {
            const int skill_vk = config_.attack_keys.empty()
                                     ? config_.key_attack
                                     : config_.attack_keys[static_cast<size_t>(i) % skill_count];
            input_.tap_key(static_cast<BYTE>(skill_vk));
            if (!smart_sleep(config_.attack_delay_ms)) break;
        }

        if (!running_.load()) break;

        // Dedicated Loot Priority phase (clears mob target first, waits for drops, loots patiently)
        if (!collect_loot()) break;

        ++cycles;
        logger::info("Macro cycle #" + std::to_string(cycles) + " completed.");

        // Optional periodic consumables / buffs in Macro Mode
        if (config_.macro_heal_every_cycles > 0 && (cycles % static_cast<unsigned int>(config_.macro_heal_every_cycles)) == 0) {
            logger::info("Periodic heal (" + BotConfig::vk_name(config_.key_heal_pot) + ").");
            input_.tap_key(static_cast<BYTE>(config_.key_heal_pot));
            if (!smart_sleep(200)) break;
        }
        if (config_.macro_mana_every_cycles > 0 && (cycles % static_cast<unsigned int>(config_.macro_mana_every_cycles)) == 0) {
            logger::info("Periodic mana (" + BotConfig::vk_name(config_.key_mana_pot) + ").");
            input_.tap_key(static_cast<BYTE>(config_.key_mana_pot));
            if (!smart_sleep(200)) break;
        }
        if (config_.macro_buff_every_cycles > 0 && (cycles % static_cast<unsigned int>(config_.macro_buff_every_cycles)) == 0) {
            logger::info("Periodic buff (" + BotConfig::vk_name(config_.key_buff) + ").");
            input_.tap_key(static_cast<BYTE>(config_.key_buff));
            if (!smart_sleep(400)) break;
        }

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

    logger::success("Auto-Farm started in Full Memory Mode.");
    logger::info("Controls: Tap " + BotConfig::vk_name(config_.key_pause) + " to Pause/Resume | Tap " +
                 BotConfig::vk_name(config_.key_stop) + " to Stop.");
    print_active_settings();

    running_.store(true);
    paused_ = false;
    pause_key_was_down_ = false;

    while (running_.load() && memory_.has_window()) {
        if (!poll_controls()) break;

        const CharacterStats stats = memory_.read_stats(config_.offsets);

        // Death safety check (from PwK-main)
        if (config_.stop_on_death && stats.max_hp > 0 && stats.hp < 1) {
            logger::error("Character died! Stopping Auto-Farm.");
            alert_beep(3, 432, 200);
            running_.store(false);
            break;
        }

        check_consumables(stats);

        if (config_.loot_before_first_target) {
            if (!collect_loot()) break;
        }

        // Acquire target via TAB (from pwbot2_64-main)
        if (memory_.read_target(config_.offsets) == 0) {
            input_.tap_key(static_cast<BYTE>(config_.key_target));
            if (!smart_sleep(config_.common_delay_ms)) break;
        }

        uint32_t target = memory_.read_target(config_.offsets);
        if (target == 0) {
            if (!smart_sleep(250)) break;
            continue;
        }

        std::ostringstream tgt_msg;
        tgt_msg << "Engaging target 0x" << std::hex << target;
        logger::info(tgt_msg.str());

        const auto engage_start = std::chrono::steady_clock::now();
        bool stuck = false;
        size_t skill_idx = 0;

        while (running_.load() && memory_.read_target(config_.offsets) != 0) {
            if (!poll_controls()) break;

            const CharacterStats live = memory_.read_stats(config_.offsets);
            if (config_.stop_on_death && live.max_hp > 0 && live.hp < 1) {
                logger::error("Character died during combat! Stopping Auto-Farm.");
                alert_beep(3, 432, 200);
                running_.store(false);
                break;
            }
            check_consumables(live);

            const int skill_vk = config_.attack_keys.empty()
                                     ? config_.key_attack
                                     : config_.attack_keys[skill_idx % config_.attack_keys.size()];
            ++skill_idx;
            input_.tap_key(static_cast<BYTE>(skill_vk));
            if (!smart_sleep(config_.attack_delay_ms)) break;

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

        // Priority loot phase before acquiring next mob
        if (!collect_loot()) break;
        print_stats(memory_.read_stats(config_.offsets));
    }

    logger::info("Auto-Farm stopped. Session kills: " + std::to_string(total_kills_));
}

void PWIBot::monitor_character_stats() {
    if (!has_memory()) {
        logger::error("Live Character Stats require resolved [offsets] in config.ini for your server.");
        return;
    }

    logger::info("Live stats monitor running (1s interval). Tap " +
                 BotConfig::vk_name(config_.key_stop) + " to return to menu.");
    running_.store(true);
    paused_ = false;
    while (running_.load()) {
        print_stats(memory_.read_stats(config_.offsets));
        if (!smart_sleep(1000)) break;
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
