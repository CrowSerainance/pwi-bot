#pragma once

#include <cstdint>
#include <string>

struct BotOffsets {
    // External 64-bit offsets (origin: pwbot2_64-main)
    uintptr_t base = 0xAC2D58;
    uintptr_t char_struct = 0x68;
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

    // Internal 32-bit reference offsets (origin: PwK-main)
    uintptr_t pwk_game = 0x843540;
    uintptr_t pwk_game_run = 0x1C;
    uintptr_t pwk_ui_manager = 0x28;
    uintptr_t pwk_game_ui_man = 0x0C;
    uintptr_t pwk_game_session = 0x94;
    uintptr_t pwk_world = 0x24;
    uintptr_t pwk_player_man = 0x3C;
    uintptr_t pwk_npc_manager = 0x30;
    uintptr_t pwk_host_player = 0x40;
};

struct BotConfig {
    std::string window_title = "Perfect World";
    std::string window_class = "ElementClient Window";
    std::string process_name = "elementclient_64.exe";
    std::string fallback_process_name = "ElementClient.exe";
    std::string moblist_file = "moblist.dat";

    // Hotkeys (Windows virtual key codes)
    int key_target = 0x09;       // VK_TAB
    int key_attack = 0x70;       // VK_F1
    int key_loot = 0x77;         // VK_F8
    int key_heal_pot = 0x31;     // '1'
    int key_mana_pot = 0x32;     // '2'
    int key_stop = 0x23;         // VK_END

    // Timings & behavior
    int common_delay_ms = 400;
    int key_hold_ms = 15;
    int loot_iterations = 5;
    int stuck_timeout_sec = 60;
    int kill_milestone = 50;
    bool use_post_message = true;

    // Safety & consumables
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
    bool save_default(const std::string& path) const;
};
