#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdint>
#include <string>

#include "config.hpp"
#include "vector.hpp"

struct CharacterStats {
    int hp = 0;
    int max_hp = 0;
    int mp = 0;
    int max_mp = 0;
    int level = 0;
    int money = 0;
    int exp = 0;
    int max_exp = 0;
    uint32_t target_id = 0;
    Vector3 position;

    int hp_percent() const {
        if (max_hp <= 0) return 0;
        return static_cast<int>((static_cast<double>(hp) / static_cast<double>(max_hp)) * 100.0);
    }

    int mp_percent() const {
        if (max_mp <= 0) return 0;
        return static_cast<int>((static_cast<double>(mp) / static_cast<double>(max_mp)) * 100.0);
    }
};

class GameMemory {
public:
    GameMemory() = default;
    ~GameMemory();

    GameMemory(const GameMemory&) = delete;
    GameMemory& operator=(const GameMemory&) = delete;

    bool attach(const BotConfig& config);
    void detach();

    // True when window handle is attached (sufficient for Macro Mode)
    bool has_window() const { return hwnd_ != nullptr && IsWindow(hwnd_); }
    // True when full memory pointer chain is resolved (Full Memory Mode)
    bool has_memory() const { return process_ != nullptr && char_struct_addr_ != 0; }
    bool is_attached() const { return has_memory(); }
    bool is_target_32bit() const { return target_is_32bit_; }

    HWND window() const { return hwnd_; }
    DWORD pid() const { return pid_; }
    uintptr_t module_base() const { return module_base_; }
    uintptr_t char_struct_addr() const { return char_struct_addr_; }
    const std::string& process_image() const { return process_image_; }

    bool refresh_character_pointer(const BotOffsets& offsets);
    CharacterStats read_stats(const BotOffsets& offsets) const;
    uint32_t read_target(const BotOffsets& offsets) const;

private:
    template <typename T>
    bool read_value(uintptr_t addr, T& out) const {
        if (!process_ || addr == 0) return false;
        SIZE_T bytes_read = 0;
        return ReadProcessMemory(process_, reinterpret_cast<LPCVOID>(addr), &out, sizeof(T), &bytes_read) &&
               bytes_read == sizeof(T);
    }

    bool read_pointer(uintptr_t addr, uintptr_t& out) const;

    static HWND find_window_for_pid(DWORD pid);
    static HWND find_window_by_partial_title(const std::string& partial_title);
    static DWORD find_pid_by_name(const std::string& exe_name);
    static uintptr_t get_main_module_base(HANDLE process, std::string& out_name);

    HWND hwnd_ = nullptr;
    DWORD pid_ = 0;
    HANDLE process_ = nullptr;
    bool target_is_32bit_ = false;
    std::string process_image_;
    uintptr_t module_base_ = 0;
    uintptr_t char_struct_addr_ = 0;
};
