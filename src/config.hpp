#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct BotOffsets {
    // Base static offset from main module (e.g., elementclient_64.exe / elementclient.exe)
    uintptr_t base = 0xAC2D58;
    // Multi-level pointer chain to character struct (e.g., {0x68} for pwbot2_64, {0x1C, 0x40} for PwK/3-level)
    std::vector<uintptr_t> pointer_chain = {0x68};

    // Character structure field offsets
    uintptr_t target = 0x70C;
    uintptr_t hp = 0x62C;
    uintptr_t max_hp = 0x688;
    uintptr_t mp = 0x630;
    uintptr_t max_mp = 0x68C;
    uintptr_t money = 0x710;
    uintptr_t exp = 0x634;
    uintptr_t max_exp = 0x634;
    uintptr_t level = 0x624;
    uintptr_t pos_x = 0x50;
    uintptr_t pos_y = 0x54;
    uintptr_t pos_z = 0x58;
};

struct BotConfig {
    std::string window_title = "Perfect World";
    std::string window_class = "ElementClient Window";
    std::string process_name = "elementclient_64.exe";
    std::string fallback_process_name = "elementclient.exe";
    std::string moblist_file = "moblist.dat";

    // Hotkeys (Windows virtual key codes or friendly names like TAB, F1, F8, ESC, END, 1-9)
    int key_target = 0x09;         // VK_TAB
    int key_clear_target = 0x1B;   // VK_ESCAPE (clears mob target before looting)
    int key_attack = 0x70;         // VK_F1
    std::vector<int> attack_keys = {0x70}; // Skill rotation (defaults to F1)
    int key_loot = 0x77;           // VK_F8 (bind Pickup action to this slot in-game)
    int key_heal_pot = 0x31;       // '1'
    int key_mana_pot = 0x32;       // '2'
    int key_buff = 0x74;           // VK_F5 (optional self-buff)
    int key_pause = 0x78;          // VK_F9 (tap to pause/resume)
    int key_stop = 0x23;           // VK_END (tap to stop immediately)

    // Input transport: "postmessage" (background-friendly), "sendmessage", or "sendinput" (foreground hardware)
    std::string input_mode = "postmessage";
    int key_hold_ms = 15;

    // Combat & Loot Priority timings
    int common_delay_ms = 400;
    int attack_delay_ms = 450;
    int pre_loot_delay_ms = 800;     // Wait for drops to hit ground before looting
    int loot_delay_ms = 750;         // Time between each pickup tap so character finishes walking/looting
    int post_loot_delay_ms = 350;    // Brief settle after looting before targeting next mob
    int loot_iterations = 6;         // Pickup taps per kill/cycle
    bool clear_target_before_loot = true;
    bool loot_before_first_target = false; // Optional loot sweep before acquiring next mob

    // Macro Mode & recovery
    int macro_attack_hits = 6;
    int macro_heal_every_cycles = 0; // 0 = disabled
    int macro_mana_every_cycles = 0; // 0 = disabled
    int macro_buff_every_cycles = 0; // 0 = disabled
    int stuck_timeout_sec = 60;
    int kill_milestone = 50;
    bool allow_macro_fallback = true;

    // Safety & consumables (Full Memory Mode)
    bool auto_heal = false;
    int heal_threshold_pct = 55;
    bool auto_mana = false;
    int mana_threshold_pct = 35;
    bool stop_on_death = true;
    bool enable_beep = true;

    // Trivia solver (origin: PwK-main)
    std::string trivia_trigger = "uanto";

    BotOffsets offsets;

    bool load_from_file(const std::string& path);
    bool save_to_file(const std::string& path) const;
    bool save_default(const std::string& path) const { return save_to_file(path); }

    static int parse_vk(const std::string& token, int fallback);
    static std::string vk_name(int vk);
    static std::vector<int> parse_vk_list_str(const std::string& text, const std::vector<int>& fallback);
    static std::string format_vk_list(const std::vector<int>& keys);
};
