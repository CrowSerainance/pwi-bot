#include "config.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace {

std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

std::string to_upper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return s;
}

bool parse_bool(const std::string& v, bool fallback) {
    const std::string low = to_lower(trim(v));
    if (low == "1" || low == "true" || low == "yes" || low == "on") return true;
    if (low == "0" || low == "false" || low == "no" || low == "off") return false;
    return fallback;
}

int parse_int(const std::string& v, int fallback) {
    try {
        return std::stoi(trim(v), nullptr, 0);
    } catch (...) {
        return fallback;
    }
}

uintptr_t parse_uintptr(const std::string& v, uintptr_t fallback) {
    try {
        return static_cast<uintptr_t>(std::stoull(trim(v), nullptr, 0));
    } catch (...) {
        return fallback;
    }
}

std::vector<uintptr_t> parse_chain(const std::string& v, const std::vector<uintptr_t>& fallback) {
    std::vector<uintptr_t> result;
    std::stringstream ss(v);
    std::string token;
    while (std::getline(ss, token, ',')) {
        const std::string cleaned = trim(token);
        if (cleaned.empty()) continue;
        try {
            result.push_back(static_cast<uintptr_t>(std::stoull(cleaned, nullptr, 0)));
        } catch (...) {
            return fallback;
        }
    }
    return result.empty() ? fallback : result;
}

std::vector<int> parse_vk_list(const std::string& v, const std::vector<int>& fallback) {
    std::vector<int> result;
    std::stringstream ss(v);
    std::string token;
    while (std::getline(ss, token, ',')) {
        const std::string cleaned = trim(token);
        if (cleaned.empty()) continue;
        const int vk = BotConfig::parse_vk(cleaned, -1);
        if (vk > 0) {
            result.push_back(vk);
        }
    }
    return result.empty() ? fallback : result;
}

} // namespace

int BotConfig::parse_vk(const std::string& token, int fallback) {
    const std::string up = to_upper(trim(token));
    if (up.empty()) return fallback;

    if (up == "TAB" || up == "VK_TAB") return 0x09;
    if (up == "ESC" || up == "ESCAPE" || up == "VK_ESCAPE") return 0x1B;
    if (up == "SPACE" || up == "VK_SPACE") return 0x20;
    if (up == "END" || up == "VK_END") return 0x23;
    if (up == "HOME" || up == "VK_HOME") return 0x24;
    if (up == "PAUSE" || up == "VK_PAUSE") return 0x13;
    if (up == "ENTER" || up == "RETURN" || up == "VK_RETURN") return 0x0D;

    if (up.size() >= 2 && up[0] == 'F' && std::isdigit(static_cast<unsigned char>(up[1]))) {
        const int fn = parse_int(up.substr(1), 0);
        if (fn >= 1 && fn <= 12) return 0x6F + fn;
    }
    if (up.size() >= 5 && up.rfind("VK_F", 0) == 0) {
        const int fn = parse_int(up.substr(4), 0);
        if (fn >= 1 && fn <= 12) return 0x6F + fn;
    }
    if (up.size() == 1 && std::isalnum(static_cast<unsigned char>(up[0]))) {
        return static_cast<int>(up[0]);
    }

    return parse_int(up, fallback);
}

std::string BotConfig::vk_name(int vk) {
    if (vk == 0x09) return "TAB";
    if (vk == 0x1B) return "ESC";
    if (vk == 0x20) return "SPACE";
    if (vk == 0x23) return "END";
    if (vk == 0x24) return "HOME";
    if (vk == 0x13) return "PAUSE";
    if (vk == 0x0D) return "ENTER";
    if (vk >= 0x70 && vk <= 0x7B) return "F" + std::to_string(vk - 0x6F);
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) {
        return std::string(1, static_cast<char>(vk));
    }
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "0x%02X", vk);
    return std::string(buf);
}

bool BotConfig::load_from_file(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        return false;
    }

    bool attack_keys_explicit = false;
    bool attack_delay_explicit = false;

    std::string section;
    std::string line;
    while (std::getline(in, line)) {
        const size_t comment_pos = line.find_first_of("#;");
        if (comment_pos != std::string::npos) {
            line = line.substr(0, comment_pos);
        }
        line = trim(line);
        if (line.empty()) continue;

        if (line.front() == '[' && line.back() == ']') {
            section = to_lower(trim(line.substr(1, line.size() - 2)));
            continue;
        }

        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;

        const std::string key = to_lower(trim(line.substr(0, eq)));
        const std::string val = trim(line.substr(eq + 1));

        if (section.empty() || section == "general" || section == "client") {
            if (key == "window_title") window_title = val;
            else if (key == "window_class") window_class = val;
            else if (key == "process_name") process_name = val;
            else if (key == "fallback_process_name") fallback_process_name = val;
            else if (key == "moblist_file") moblist_file = val;
            else if (key == "trivia_trigger") trivia_trigger = val;
        }
        if (section.empty() || section == "hotkeys") {
            if (key == "key_target") key_target = parse_vk(val, key_target);
            else if (key == "key_clear_target") key_clear_target = parse_vk(val, key_clear_target);
            else if (key == "key_attack") key_attack = parse_vk(val, key_attack);
            else if (key == "attack_keys") {
                attack_keys = parse_vk_list(val, attack_keys);
                attack_keys_explicit = true;
            }
            else if (key == "key_loot") key_loot = parse_vk(val, key_loot);
            else if (key == "key_heal_pot") key_heal_pot = parse_vk(val, key_heal_pot);
            else if (key == "key_mana_pot") key_mana_pot = parse_vk(val, key_mana_pot);
            else if (key == "key_buff") key_buff = parse_vk(val, key_buff);
            else if (key == "key_pause") key_pause = parse_vk(val, key_pause);
            else if (key == "key_stop") key_stop = parse_vk(val, key_stop);
        }
        if (section.empty() || section == "bot" || section == "loot") {
            if (key == "common_delay_ms") common_delay_ms = parse_int(val, common_delay_ms);
            else if (key == "attack_delay_ms") {
                attack_delay_ms = parse_int(val, attack_delay_ms);
                attack_delay_explicit = true;
            }
            else if (key == "pre_loot_delay_ms") pre_loot_delay_ms = parse_int(val, pre_loot_delay_ms);
            else if (key == "loot_delay_ms") loot_delay_ms = parse_int(val, loot_delay_ms);
            else if (key == "post_loot_delay_ms") post_loot_delay_ms = parse_int(val, post_loot_delay_ms);
            else if (key == "key_hold_ms") key_hold_ms = parse_int(val, key_hold_ms);
            else if (key == "loot_iterations") loot_iterations = parse_int(val, loot_iterations);
            else if (key == "clear_target_before_loot") clear_target_before_loot = parse_bool(val, clear_target_before_loot);
            else if (key == "loot_before_first_target") loot_before_first_target = parse_bool(val, loot_before_first_target);
            else if (key == "macro_attack_hits") macro_attack_hits = parse_int(val, macro_attack_hits);
            else if (key == "macro_heal_every_cycles") macro_heal_every_cycles = parse_int(val, macro_heal_every_cycles);
            else if (key == "macro_mana_every_cycles") macro_mana_every_cycles = parse_int(val, macro_mana_every_cycles);
            else if (key == "macro_buff_every_cycles") macro_buff_every_cycles = parse_int(val, macro_buff_every_cycles);
            else if (key == "stuck_timeout_sec") stuck_timeout_sec = parse_int(val, stuck_timeout_sec);
            else if (key == "kill_milestone") kill_milestone = parse_int(val, kill_milestone);
            else if (key == "input_mode") input_mode = to_lower(val);
            else if (key == "use_post_message") {
                input_mode = parse_bool(val, true) ? "postmessage" : "sendmessage";
            }
            else if (key == "allow_macro_fallback") allow_macro_fallback = parse_bool(val, allow_macro_fallback);
            else if (key == "auto_heal") auto_heal = parse_bool(val, auto_heal);
            else if (key == "heal_threshold_pct") heal_threshold_pct = parse_int(val, heal_threshold_pct);
            else if (key == "auto_mana") auto_mana = parse_bool(val, auto_mana);
            else if (key == "mana_threshold_pct") mana_threshold_pct = parse_int(val, mana_threshold_pct);
            else if (key == "stop_on_death") stop_on_death = parse_bool(val, stop_on_death);
            else if (key == "enable_beep") enable_beep = parse_bool(val, enable_beep);
        }
        if (section.empty() || section == "offsets") {
            if (key == "base") offsets.base = parse_uintptr(val, offsets.base);
            else if (key == "pointer_chain") offsets.pointer_chain = parse_chain(val, offsets.pointer_chain);
            else if (key == "char_struct") offsets.pointer_chain = {parse_uintptr(val, 0x68)};
            else if (key == "target") offsets.target = parse_uintptr(val, offsets.target);
            else if (key == "hp") offsets.hp = parse_uintptr(val, offsets.hp);
            else if (key == "max_hp") offsets.max_hp = parse_uintptr(val, offsets.max_hp);
            else if (key == "mp") offsets.mp = parse_uintptr(val, offsets.mp);
            else if (key == "max_mp") offsets.max_mp = parse_uintptr(val, offsets.max_mp);
            else if (key == "money") offsets.money = parse_uintptr(val, offsets.money);
            else if (key == "exp") offsets.exp = parse_uintptr(val, offsets.exp);
            else if (key == "max_exp") offsets.max_exp = parse_uintptr(val, offsets.max_exp);
            else if (key == "level") offsets.level = parse_uintptr(val, offsets.level);
            else if (key == "pos_x") offsets.pos_x = parse_uintptr(val, offsets.pos_x);
            else if (key == "pos_y") offsets.pos_y = parse_uintptr(val, offsets.pos_y);
            else if (key == "pos_z") offsets.pos_z = parse_uintptr(val, offsets.pos_z);
        }
    }

    if (!attack_keys_explicit) {
        attack_keys = {key_attack};
    }
    if (!attack_delay_explicit) {
        attack_delay_ms = common_delay_ms;
    }

    return true;
}

std::vector<int> BotConfig::parse_vk_list_str(const std::string& text, const std::vector<int>& fallback) {
    return parse_vk_list(text, fallback);
}

std::string BotConfig::format_vk_list(const std::vector<int>& keys) {
    std::ostringstream oss;
    for (size_t i = 0; i < keys.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << vk_name(keys[i]);
    }
    return oss.str();
}

bool BotConfig::save_to_file(const std::string& path) const {
    std::ofstream out(path);
    if (!out.is_open()) {
        return false;
    }

    auto hex_str = [](uintptr_t v) {
        char buf[32]{};
        std::snprintf(buf, sizeof(buf), "0x%llX", static_cast<unsigned long long>(v));
        return std::string(buf);
    };

    std::ostringstream chain_ss;
    for (size_t i = 0; i < offsets.pointer_chain.size(); ++i) {
        if (i > 0) chain_ss << ", ";
        chain_ss << hex_str(offsets.pointer_chain[i]);
    }

    out << "# Consolidated Perfect World Bot Configuration (pwbot2_64 + PwK)\n\n"
        << "[client]\n"
        << "window_title = " << window_title << "\n"
        << "window_class = " << window_class << "\n"
        << "process_name = " << process_name << "\n"
        << "fallback_process_name = " << fallback_process_name << "\n"
        << "moblist_file = " << moblist_file << "\n"
        << "trivia_trigger = " << trivia_trigger << "\n\n"
        << "[hotkeys]\n"
        << "# Friendly key names (TAB, ESC, F1-F12, 0-9, A-Z, END) or hex VK codes\n"
        << "key_target = " << vk_name(key_target) << "\n"
        << "key_clear_target = " << vk_name(key_clear_target) << "\n"
        << "attack_keys = " << format_vk_list(attack_keys.empty() ? std::vector<int>{key_attack} : attack_keys) << "\n"
        << "key_loot = " << vk_name(key_loot) << "\n"
        << "key_heal_pot = " << vk_name(key_heal_pot) << "\n"
        << "key_mana_pot = " << vk_name(key_mana_pot) << "\n"
        << "key_buff = " << vk_name(key_buff) << "\n"
        << "key_pause = " << vk_name(key_pause) << "\n"
        << "key_stop = " << vk_name(key_stop) << "\n\n"
        << "[loot]\n"
        << "# Loot-priority tuning so drops are picked up before targeting the next mob\n"
        << "clear_target_before_loot = " << (clear_target_before_loot ? "true" : "false") << "\n"
        << "loot_before_first_target = " << (loot_before_first_target ? "true" : "false") << "\n"
        << "pre_loot_delay_ms = " << pre_loot_delay_ms << "\n"
        << "loot_delay_ms = " << loot_delay_ms << "\n"
        << "post_loot_delay_ms = " << post_loot_delay_ms << "\n"
        << "loot_iterations = " << loot_iterations << "\n\n"
        << "[bot]\n"
        << "# input_mode: postmessage (background), sendmessage, or sendinput (foreground hardware)\n"
        << "input_mode = " << input_mode << "\n"
        << "key_hold_ms = " << key_hold_ms << "\n"
        << "common_delay_ms = " << common_delay_ms << "\n"
        << "attack_delay_ms = " << attack_delay_ms << "\n"
        << "macro_attack_hits = " << macro_attack_hits << "\n"
        << "macro_heal_every_cycles = " << macro_heal_every_cycles << "\n"
        << "macro_mana_every_cycles = " << macro_mana_every_cycles << "\n"
        << "macro_buff_every_cycles = " << macro_buff_every_cycles << "\n"
        << "stuck_timeout_sec = " << stuck_timeout_sec << "\n"
        << "kill_milestone = " << kill_milestone << "\n"
        << "allow_macro_fallback = " << (allow_macro_fallback ? "true" : "false") << "\n"
        << "auto_heal = " << (auto_heal ? "true" : "false") << "\n"
        << "heal_threshold_pct = " << heal_threshold_pct << "\n"
        << "auto_mana = " << (auto_mana ? "true" : "false") << "\n"
        << "mana_threshold_pct = " << mana_threshold_pct << "\n"
        << "stop_on_death = " << (stop_on_death ? "true" : "false") << "\n"
        << "enable_beep = " << (enable_beep ? "true" : "false") << "\n\n"
        << "[offsets]\n"
        << "# Default PW 1.6.x x64 offsets (from pwbot2_64-main; update per server/patch).\n"
        << "# Supports multi-level pointer chains (e.g. 0x68 or 0x1C, 0x40).\n"
        << "base = " << hex_str(offsets.base) << "\n"
        << "pointer_chain = " << chain_ss.str() << "\n"
        << "target = " << hex_str(offsets.target) << "\n"
        << "hp = " << hex_str(offsets.hp) << "\n"
        << "max_hp = " << hex_str(offsets.max_hp) << "\n"
        << "mp = " << hex_str(offsets.mp) << "\n"
        << "max_mp = " << hex_str(offsets.max_mp) << "\n"
        << "money = " << hex_str(offsets.money) << "\n"
        << "exp = " << hex_str(offsets.exp) << "\n"
        << "max_exp = " << hex_str(offsets.max_exp) << "\n"
        << "level = " << hex_str(offsets.level) << "\n"
        << "pos_x = " << hex_str(offsets.pos_x) << "\n"
        << "pos_y = " << hex_str(offsets.pos_y) << "\n"
        << "pos_z = " << hex_str(offsets.pos_z) << "\n";

    return true;
}
