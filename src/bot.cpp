#include "bot.hpp"
#include "logger.hpp"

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

PWIBot::~PWIBot() {
    stop();
    wait_worker();
}

void PWIBot::update_config(BotConfig config) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    config_ = std::move(config);
    trivia_ = TriviaSolver(config_.trivia_trigger);
    input_.set_mode_from_string(config_.input_mode, config_.key_hold_ms);
    if (memory_.has_window()) {
        input_.set_window(memory_.window());
    }
}

BotConfig PWIBot::config() const {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return config_;
}

bool PWIBot::has_window() const {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return memory_.has_window();
}

bool PWIBot::has_memory() const {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return memory_.has_memory();
}

bool PWIBot::is_attached() const {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return memory_.has_memory() || (config_.allow_macro_fallback && memory_.has_window());
}

bool PWIBot::attach() {
    std::lock_guard<std::mutex> lock(state_mutex_);
    const bool ok = memory_.attach(config_);
    if (memory_.has_window()) {
        input_.set_window(memory_.window());
        input_.set_mode_from_string(config_.input_mode, config_.key_hold_ms);
    }
    return ok;
}

void PWIBot::toggle_pause() {
    if (!running_.load()) return;
    const bool next = !paused_.load();
    paused_.store(next);
    if (next) {
        logger::warn("PAUSED — press " + BotConfig::vk_name(config().key_pause) + " or Resume to continue.");
    } else {
        logger::success("RESUMED.");
    }
}

void PWIBot::stop() {
    running_.store(false);
    paused_.store(false);
}

void PWIBot::wait_worker() {
    if (worker_.joinable()) {
        worker_.join();
    }
}

bool PWIBot::start_auto_farm_async() {
    if (running_.load() || sweeping_loot_.load()) return false;
    wait_worker();
    if (!has_window()) {
        logger::error("Cannot start Auto-Farm: Perfect World window not found. Click Re-Attach first.");
        return false;
    }
    session_start_ = std::chrono::steady_clock::now();
    running_.store(true);
    paused_.store(false);
    worker_ = std::thread([this]() {
        run_auto_farm();
    });
    return true;
}

bool PWIBot::start_loot_sweep_async() {
    if (running_.load() || sweeping_loot_.load()) return false;
    wait_worker();
    if (!has_window()) {
        logger::error("Cannot test loot: Perfect World window not found. Click Re-Attach first.");
        return false;
    }
    sweeping_loot_.store(true);
    worker_ = std::thread([this]() {
        run_loot_sweep_test();
        sweeping_loot_.store(false);
    });
    return true;
}

BotTelemetry PWIBot::telemetry() const {
    BotTelemetry t{};
    std::lock_guard<std::mutex> lock(state_mutex_);
    t.has_window = memory_.has_window();
    t.has_memory = memory_.has_memory();
    t.running = running_.load();
    t.paused = paused_.load();
    t.sweeping_loot = sweeping_loot_.load();
    t.target_is_32bit = memory_.is_target_32bit();
    t.pid = memory_.pid();
    t.module_name = memory_.process_image();
    t.session_kills = total_kills_.load();
    t.session_cycles = total_cycles_.load();
    if (t.running) {
        t.uptime_sec = std::chrono::duration_cast<std::chrono::seconds>(
                           std::chrono::steady_clock::now() - session_start_)
                           .count();
    }
    if (t.has_memory) {
        t.stats = memory_.read_stats(config_.offsets);
    }
    return t;
}

std::optional<TriviaResult> PWIBot::solve_trivia(const std::string& text) const {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return trivia_.solve_message(text, false);
}

void PWIBot::alert_beep(int count, DWORD freq, DWORD dur_ms) const {
    if (!config().enable_beep) return;
    for (int i = 0; i < count; ++i) {
        Beep(freq, dur_ms);
    }
}

bool PWIBot::poll_controls() {
    const BotConfig cfg = config();
    if ((GetAsyncKeyState(cfg.key_stop) & 0x8000) != 0) {
        logger::warn("Stop key (" + BotConfig::vk_name(cfg.key_stop) + ") pressed. Halting.");
        running_.store(false);
        paused_.store(false);
        return false;
    }

    const bool pause_down = (GetAsyncKeyState(cfg.key_pause) & 0x8000) != 0;
    if (pause_down && !pause_key_was_down_) {
        toggle_pause();
    }
    pause_key_was_down_ = pause_down;

    while (paused_.load() && running_.load()) {
        Sleep(40);
        if ((GetAsyncKeyState(cfg.key_stop) & 0x8000) != 0) {
            logger::warn("Stop key pressed while paused. Halting.");
            running_.store(false);
            paused_.store(false);
            return false;
        }
        const bool p_down = (GetAsyncKeyState(cfg.key_pause) & 0x8000) != 0;
        if (p_down && !pause_key_was_down_) {
            toggle_pause();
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
    const BotConfig cfg = config();
    std::ostringstream skills;
    for (size_t i = 0; i < cfg.attack_keys.size(); ++i) {
        if (i > 0) skills << ", ";
        skills << BotConfig::vk_name(cfg.attack_keys[i]);
    }
    logger::info("Active Settings: Input=" + cfg.input_mode + " (" + std::to_string(cfg.key_hold_ms) + "ms)" +
                 " | Target=" + BotConfig::vk_name(cfg.key_target) +
                 " | Clear=" + BotConfig::vk_name(cfg.key_clear_target) +
                 " | Attack=[" + skills.str() + "]" +
                 " | Loot=" + BotConfig::vk_name(cfg.key_loot) +
                 " (" + std::to_string(cfg.loot_iterations) + "x @ " + std::to_string(cfg.loot_delay_ms) +
                 "ms, pre=" + std::to_string(cfg.pre_loot_delay_ms) + "ms)");
}

bool PWIBot::collect_loot() {
    const BotConfig cfg = config();
    if (cfg.loot_iterations <= 0) return true;

    // 1. Clear any lingering mob target so the character stops chasing nearby mobs and focuses on drops.
    if (cfg.clear_target_before_loot) {
        input_.tap_key(static_cast<BYTE>(cfg.key_clear_target));
        if (!smart_sleep(150)) return false;
    }

    // 2. Wait for mob death drop animation to land on the ground before pressing Pickup.
    if (cfg.pre_loot_delay_ms > 0) {
        if (!smart_sleep(cfg.pre_loot_delay_ms)) return false;
    }

    logger::cyan("Loot Priority Phase: " + BotConfig::vk_name(cfg.key_loot) +
                 " (" + std::to_string(cfg.loot_iterations) + "x @ " +
                 std::to_string(cfg.loot_delay_ms) + "ms)...");

    // 3. Patiently tap pickup so the character finishes walking to and picking up each drop.
    for (int i = 0; i < cfg.loot_iterations; ++i) {
        if (!poll_controls()) return false;

        if (has_memory() && cfg.clear_target_before_loot) {
            uint32_t cur_target = 0;
            {
                std::lock_guard<std::mutex> lock(state_mutex_);
                cur_target = memory_.read_target(cfg.offsets);
            }
            if (cur_target != 0) {
                input_.tap_key(static_cast<BYTE>(cfg.key_clear_target));
                if (!smart_sleep(100)) return false;
            }
        }

        input_.tap_key(static_cast<BYTE>(cfg.key_loot));
        if (!smart_sleep(cfg.loot_delay_ms)) return false;
    }

    // 4. Brief settle before returning to TAB targeting.
    if (cfg.post_loot_delay_ms > 0) {
        if (!smart_sleep(cfg.post_loot_delay_ms)) return false;
    }

    return true;
}

void PWIBot::check_consumables(const CharacterStats& s) const {
    const BotConfig cfg = config();
    if (cfg.auto_heal && s.max_hp > 0 && s.hp_percent() <= cfg.heal_threshold_pct) {
        logger::warn("HP low (" + std::to_string(s.hp_percent()) + "%), pressing heal (" +
                     BotConfig::vk_name(cfg.key_heal_pot) + ").");
        input_.tap_key(static_cast<BYTE>(cfg.key_heal_pot));
    }
    if (cfg.auto_mana && s.max_mp > 0 && s.mp_percent() <= cfg.mana_threshold_pct) {
        logger::warn("MP low (" + std::to_string(s.mp_percent()) + "%), pressing mana (" +
                     BotConfig::vk_name(cfg.key_mana_pot) + ").");
        input_.tap_key(static_cast<BYTE>(cfg.key_mana_pot));
    }
}

void PWIBot::run_loot_sweep_test() {
    if (!has_window()) {
        logger::error("Cannot test loot: Perfect World window not found. Re-Attach first.");
        return;
    }
    const BotConfig cfg = config();
    logger::info("Running single Loot Priority test sweep...");
    if (cfg.input_mode == "sendinput") {
        logger::warn("input_mode=sendinput: focus Perfect World within 3 seconds...");
        Sleep(3000);
    }
    running_.store(true);
    paused_.store(false);
    collect_loot();
    running_.store(false);
    logger::success("Loot test sweep finished. Verify drops were picked up (adjust key_loot or input_mode if needed).");
}

void PWIBot::run_macro_farm() {
    const BotConfig initial_cfg = config();
    logger::success("Auto-Farm started in Window-Only (Macro) Mode.");
    logger::info("Controls: Tap " + BotConfig::vk_name(initial_cfg.key_pause) + " to Pause/Resume | Tap " +
                 BotConfig::vk_name(initial_cfg.key_stop) + " to Stop.");
    print_active_settings();

    if (initial_cfg.input_mode == "sendinput") {
        logger::warn("input_mode=sendinput active: focus the Perfect World window (starting in 3s)...");
        Sleep(3000);
    }

    session_start_ = std::chrono::steady_clock::now();
    running_.store(true);
    paused_.store(false);
    pause_key_was_down_ = false;

    while (running_.load() && has_window()) {
        if (!poll_controls()) break;
        const BotConfig cfg = config();

        if (cfg.loot_before_first_target) {
            if (!collect_loot()) break;
        }

        // Acquire target via TAB
        input_.tap_key(static_cast<BYTE>(cfg.key_target));
        if (!smart_sleep(cfg.common_delay_ms)) break;

        // Attack skill rotation
        const int hits = cfg.macro_attack_hits > 0 ? cfg.macro_attack_hits : 6;
        const size_t skill_count = cfg.attack_keys.empty() ? 1 : cfg.attack_keys.size();
        for (int i = 0; i < hits && running_.load(); ++i) {
            const int skill_vk = cfg.attack_keys.empty()
                                     ? cfg.key_attack
                                     : cfg.attack_keys[static_cast<size_t>(i) % skill_count];
            input_.tap_key(static_cast<BYTE>(skill_vk));
            if (!smart_sleep(cfg.attack_delay_ms)) break;
        }

        if (!running_.load()) break;

        // Dedicated Loot Priority phase
        if (!collect_loot()) break;

        const unsigned int cycles = ++total_cycles_;
        logger::info("Macro cycle #" + std::to_string(cycles) + " completed.");

        if (cfg.macro_heal_every_cycles > 0 && (cycles % static_cast<unsigned int>(cfg.macro_heal_every_cycles)) == 0) {
            logger::info("Periodic heal (" + BotConfig::vk_name(cfg.key_heal_pot) + ").");
            input_.tap_key(static_cast<BYTE>(cfg.key_heal_pot));
            if (!smart_sleep(200)) break;
        }
        if (cfg.macro_mana_every_cycles > 0 && (cycles % static_cast<unsigned int>(cfg.macro_mana_every_cycles)) == 0) {
            logger::info("Periodic mana (" + BotConfig::vk_name(cfg.key_mana_pot) + ").");
            input_.tap_key(static_cast<BYTE>(cfg.key_mana_pot));
            if (!smart_sleep(200)) break;
        }
        if (cfg.macro_buff_every_cycles > 0 && (cycles % static_cast<unsigned int>(cfg.macro_buff_every_cycles)) == 0) {
            logger::info("Periodic buff (" + BotConfig::vk_name(cfg.key_buff) + ").");
            input_.tap_key(static_cast<BYTE>(cfg.key_buff));
            if (!smart_sleep(400)) break;
        }

        if (cfg.kill_milestone > 0 && (cycles % static_cast<unsigned int>(cfg.kill_milestone)) == 0) {
            logger::purple("Milestone: " + std::to_string(cycles) + " macro cycles completed!");
            alert_beep(1, 528, 150);
        }
    }

    if (!has_window()) {
        logger::warn("Game window closed. Stopping Macro Auto-Farm.");
    }
    running_.store(false);
    paused_.store(false);
    logger::info("Macro Auto-Farm stopped (total cycles: " + std::to_string(total_cycles_.load()) + ").");
}

void PWIBot::run_auto_farm() {
    if (!has_window()) {
        logger::error("Cannot start Auto-Farm: Perfect World window not found. Re-Attach first.");
        running_.store(false);
        return;
    }

    if (!has_memory()) {
        if (config().allow_macro_fallback) {
            run_macro_farm();
        } else {
            logger::error("Memory offsets unresolved and allow_macro_fallback=false in config.ini.");
            running_.store(false);
        }
        return;
    }

    const BotConfig initial_cfg = config();
    logger::success("Auto-Farm started in Full Memory Mode.");
    logger::info("Controls: Tap " + BotConfig::vk_name(initial_cfg.key_pause) + " to Pause/Resume | Tap " +
                 BotConfig::vk_name(initial_cfg.key_stop) + " to Stop.");
    print_active_settings();

    session_start_ = std::chrono::steady_clock::now();
    running_.store(true);
    paused_.store(false);
    pause_key_was_down_ = false;

    while (running_.load() && has_window()) {
        if (!poll_controls()) break;
        const BotConfig cfg = config();

        CharacterStats stats{};
        uint32_t cur_target = 0;
        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            stats = memory_.read_stats(cfg.offsets);
            cur_target = stats.target_id;
        }

        if (cfg.stop_on_death && stats.max_hp > 0 && stats.hp < 1) {
            logger::error("Character died! Stopping Auto-Farm.");
            alert_beep(3, 432, 200);
            running_.store(false);
            break;
        }

        check_consumables(stats);

        if (cfg.loot_before_first_target) {
            if (!collect_loot()) break;
        }

        if (cur_target == 0) {
            input_.tap_key(static_cast<BYTE>(cfg.key_target));
            if (!smart_sleep(cfg.common_delay_ms)) break;
        }

        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            cur_target = memory_.read_target(cfg.offsets);
        }
        if (cur_target == 0) {
            if (!smart_sleep(250)) break;
            continue;
        }

        std::ostringstream tgt_msg;
        tgt_msg << "Engaging target 0x" << std::hex << cur_target;
        logger::info(tgt_msg.str());

        const auto engage_start = std::chrono::steady_clock::now();
        bool stuck = false;
        size_t skill_idx = 0;

        while (running_.load()) {
            uint32_t active_tgt = 0;
            CharacterStats live{};
            {
                std::lock_guard<std::mutex> lock(state_mutex_);
                live = memory_.read_stats(cfg.offsets);
                active_tgt = live.target_id;
            }
            if (active_tgt == 0) break;
            if (!poll_controls()) break;

            if (cfg.stop_on_death && live.max_hp > 0 && live.hp < 1) {
                logger::error("Character died during combat! Stopping Auto-Farm.");
                alert_beep(3, 432, 200);
                running_.store(false);
                break;
            }
            check_consumables(live);

            const int skill_vk = cfg.attack_keys.empty()
                                     ? cfg.key_attack
                                     : cfg.attack_keys[skill_idx % cfg.attack_keys.size()];
            ++skill_idx;
            input_.tap_key(static_cast<BYTE>(skill_vk));
            if (!smart_sleep(cfg.attack_delay_ms)) break;

            const auto elapsed_sec = std::chrono::duration_cast<std::chrono::seconds>(
                                         std::chrono::steady_clock::now() - engage_start)
                                         .count();
            if (cfg.stuck_timeout_sec > 0 && elapsed_sec >= cfg.stuck_timeout_sec) {
                logger::warn("Stuck on target for >" + std::to_string(cfg.stuck_timeout_sec) +
                             "s. Executing unstuck maneuver (W/D/A)...");
                input_.perform_unstuck_maneuver();
                stuck = true;
                break;
            }
        }

        if (!running_.load()) break;
        if (stuck) continue;

        const unsigned int kills = ++total_kills_;
        logger::success("Mob defeated. Total kills: " + std::to_string(kills));

        if (cfg.kill_milestone > 0 && (kills % static_cast<unsigned int>(cfg.kill_milestone)) == 0) {
            logger::purple("Milestone reached: " + std::to_string(kills) + " monsters killed!");
            alert_beep(1, 528, 150);
        }

        if (!collect_loot()) break;

        CharacterStats post{};
        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            post = memory_.read_stats(cfg.offsets);
        }
        print_stats(post);
    }

    running_.store(false);
    paused_.store(false);
    logger::info("Auto-Farm stopped. Session kills: " + std::to_string(total_kills_.load()));
}

void PWIBot::monitor_character_stats() {
    if (!has_memory()) {
        logger::error("Live Character Stats require resolved [offsets] in config.ini for your server.");
        return;
    }

    logger::info("Live stats monitor running (1s interval). Tap " +
                 BotConfig::vk_name(config().key_stop) + " to return to menu.");
    running_.store(true);
    paused_.store(false);
    while (running_.load()) {
        CharacterStats s{};
        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            s = memory_.read_stats(config_.offsets);
        }
        print_stats(s);
        if (!smart_sleep(1000)) break;
    }
    running_.store(false);
}

void PWIBot::manage_moblist() {
    const BotConfig cfg = config();
    std::ifstream in(cfg.moblist_file, std::ios::binary | std::ios::ate);
    moblist_.clear();

    if (in.is_open()) {
        const std::streamsize size = in.tellg();
        if (size > 0 && (size % static_cast<std::streamsize>(sizeof(uint32_t))) == 0) {
            in.seekg(0, std::ios::beg);
            moblist_.resize(static_cast<size_t>(size / sizeof(uint32_t)));
            in.read(reinterpret_cast<char*>(moblist_.data()), size);
            logger::success("Loaded " + std::to_string(moblist_.size()) + " targets from " + cfg.moblist_file);
            for (size_t i = 0; i < moblist_.size(); ++i) {
                std::ostringstream oss;
                oss << "  [" << (i + 1) << "] 0x" << std::hex << moblist_[i];
                logger::info(oss.str());
            }
            return;
        }
    }

    if (!has_memory()) {
        logger::warn("No existing " + cfg.moblist_file +
                     " and memory offsets are not resolved to record target IDs.");
        return;
    }

    logger::info("Recording 5 distinct targets from game client into " + cfg.moblist_file + "...");
    uint32_t prev = 0;
    while (moblist_.size() < 5) {
        if ((GetAsyncKeyState(cfg.key_stop) & 0x8000) != 0) {
            logger::warn("Moblist recording cancelled.");
            return;
        }
        uint32_t cur = 0;
        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            cur = memory_.read_target(cfg.offsets);
        }
        if (cur != 0 && cur != prev) {
            moblist_.push_back(cur);
            prev = cur;
            std::ostringstream oss;
            oss << "Recorded target " << moblist_.size() << "/5: 0x" << std::hex << cur;
            logger::success(oss.str());
        }
        Sleep(300);
    }

    std::ofstream out(cfg.moblist_file, std::ios::binary | std::ios::trunc);
    if (out.is_open()) {
        out.write(reinterpret_cast<const char*>(moblist_.data()),
                  static_cast<std::streamsize>(moblist_.size() * sizeof(uint32_t)));
        logger::success("Saved moblist to " + cfg.moblist_file);
    } else {
        logger::error("Failed to write " + cfg.moblist_file);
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
        const auto res = solve_trivia(line);
        if (res.has_value()) {
            logger::success("Expression: " + res->expression + " = " + res->formatted_answer);
            alert_beep(1, 432, 180);
        } else {
            logger::warn("Could not parse a valid math expression from input.");
        }
    }
}
