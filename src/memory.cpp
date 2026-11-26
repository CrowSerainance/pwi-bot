#include "memory.hpp"
#include "logger.hpp"

#include <psapi.h>
#include <tlhelp32.h>

#include <cstring>
#include <sstream>

GameMemory::~GameMemory() {
    detach();
}

void GameMemory::detach() {
    if (process_) {
        CloseHandle(process_);
        process_ = nullptr;
    }
    hwnd_ = nullptr;
    pid_ = 0;
    module_base_ = 0;
    char_struct_addr_ = 0;
}

DWORD GameMemory::find_pid_by_name(const std::string& exe_name) {
    if (exe_name.empty()) return 0;

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;

    PROCESSENTRY32 pe{};
    pe.dwSize = sizeof(pe);
    DWORD found_pid = 0;

    if (Process32First(snap, &pe)) {
        do {
            if (_stricmp(pe.szExeFile, exe_name.c_str()) == 0) {
                found_pid = pe.th32ProcessID;
                break;
            }
        } while (Process32Next(snap, &pe));
    }

    CloseHandle(snap);
    return found_pid;
}

HWND GameMemory::find_window_for_pid(DWORD target_pid) {
    struct EnumCtx {
        DWORD pid;
        HWND hwnd;
    } ctx{target_pid, nullptr};

    EnumWindows(
        [](HWND hwnd, LPARAM lparam) -> BOOL {
            auto* c = reinterpret_cast<EnumCtx*>(lparam);
            DWORD wpid = 0;
            GetWindowThreadProcessId(hwnd, &wpid);
            if (wpid == c->pid && IsWindowVisible(hwnd)) {
                c->hwnd = hwnd;
                return FALSE;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&ctx));

    return ctx.hwnd;
}

uintptr_t GameMemory::get_main_module_base(HANDLE process) {
    if (!process) return 0;
    HMODULE mods[1024]{};
    DWORD needed = 0;
    if (!EnumProcessModules(process, mods, sizeof(mods), &needed) || needed < sizeof(HMODULE)) {
        return 0;
    }
    return reinterpret_cast<uintptr_t>(mods[0]);
}

bool GameMemory::attach(const BotConfig& config) {
    detach();

    // 1. Try exact configured window title
    if (!config.window_title.empty()) {
        hwnd_ = FindWindowA(nullptr, config.window_title.c_str());
    }
    // 2. Try Perfect World's standard window class (from PwK-main)
    if (!hwnd_ && !config.window_class.empty()) {
        hwnd_ = FindWindowA(config.window_class.c_str(), nullptr);
    }

    if (hwnd_) {
        GetWindowThreadProcessId(hwnd_, &pid_);
    } else {
        // 3. Fallback to process name search (x64 then x86)
        pid_ = find_pid_by_name(config.process_name);
        if (pid_ == 0) {
            pid_ = find_pid_by_name(config.fallback_process_name);
        }
        if (pid_ != 0) {
            hwnd_ = find_window_for_pid(pid_);
        }
    }

    if (pid_ == 0) {
        logger::error("Unable to locate Perfect World client window or process.");
        return false;
    }

    process_ = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid_);
    if (!process_) {
        logger::error("OpenProcess() failed (error " + std::to_string(GetLastError()) +
                      "). Try running pwi-bot.exe as Administrator.");
        detach();
        return false;
    }

    module_base_ = get_main_module_base(process_);
    if (module_base_ == 0) {
        logger::error("EnumProcessModules() failed. Ensure architecture matches target client (x64).");
        detach();
        return false;
    }

    if (!refresh_character_pointer(config.offsets)) {
        logger::warn("Attached to PID " + std::to_string(pid_) +
                     ", but failed to resolve character pointer. Check [offsets] in config.ini for your server.");
        return false;
    }

    std::ostringstream oss;
    oss << "Attached to PID " << pid_ << " | Base: 0x" << std::hex << module_base_
        << " | CharStruct: 0x" << char_struct_addr_;
    logger::success(oss.str());
    return true;
}

bool GameMemory::refresh_character_pointer(const BotOffsets& offsets) {
    uintptr_t base_ptr = 0;
    if (!read_value(module_base_ + offsets.base, base_ptr) || base_ptr == 0) {
        char_struct_addr_ = 0;
        return false;
    }

    uintptr_t char_ptr = 0;
    if (!read_value(base_ptr + offsets.char_struct, char_ptr) || char_ptr == 0) {
        char_struct_addr_ = 0;
        return false;
    }

    char_struct_addr_ = char_ptr;
    return true;
}

uint32_t GameMemory::read_target(const BotOffsets& offsets) const {
    uint32_t target = 0;
    read_value(char_struct_addr_ + offsets.target, target);
    return target;
}

CharacterStats GameMemory::read_stats(const BotOffsets& offsets) const {
    CharacterStats s{};
    read_value(char_struct_addr_ + offsets.hp, s.hp);
    read_value(char_struct_addr_ + offsets.max_hp, s.max_hp);
    read_value(char_struct_addr_ + offsets.mp, s.mp);
    read_value(char_struct_addr_ + offsets.max_mp, s.max_mp);
    read_value(char_struct_addr_ + offsets.level, s.level);
    read_value(char_struct_addr_ + offsets.money, s.money);
    read_value(char_struct_addr_ + offsets.exp, s.exp);
    read_value(char_struct_addr_ + offsets.max_exp, s.max_exp);
    read_value(char_struct_addr_ + offsets.target, s.target_id);
    read_value(char_struct_addr_ + offsets.pos_x, s.position.x);
    read_value(char_struct_addr_ + offsets.pos_y, s.position.y);
    read_value(char_struct_addr_ + offsets.pos_z, s.position.z);
    return s;
}
