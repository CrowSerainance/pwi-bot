#include "memory.hpp"
#include "logger.hpp"

#include <psapi.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <sstream>

namespace {

std::string to_lower_copy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

} // namespace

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
    target_is_32bit_ = false;
    process_image_.clear();
    module_base_ = 0;
    char_struct_addr_ = 0;
}

bool GameMemory::read_pointer(uintptr_t addr, uintptr_t& out) const {
    if (target_is_32bit_) {
        uint32_t ptr32 = 0;
        if (!read_value(addr, ptr32)) return false;
        out = static_cast<uintptr_t>(ptr32);
        return true;
    }
    uint64_t ptr64 = 0;
    if (!read_value(addr, ptr64)) return false;
    out = static_cast<uintptr_t>(ptr64);
    return true;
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

HWND GameMemory::find_window_by_partial_title(const std::string& partial_title) {
    if (partial_title.empty()) return nullptr;
    struct EnumCtx {
        std::string needle;
        HWND hwnd;
    } ctx{to_lower_copy(partial_title), nullptr};

    EnumWindows(
        [](HWND hwnd, LPARAM lparam) -> BOOL {
            if (!IsWindowVisible(hwnd)) return TRUE;
            auto* c = reinterpret_cast<EnumCtx*>(lparam);
            char title[256]{};
            if (GetWindowTextA(hwnd, title, sizeof(title)) > 0) {
                if (to_lower_copy(title).find(c->needle) != std::string::npos) {
                    c->hwnd = hwnd;
                    return FALSE;
                }
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&ctx));

    return ctx.hwnd;
}

uintptr_t GameMemory::get_main_module_base(HANDLE process, std::string& out_name) {
    if (!process) return 0;
    HMODULE mods[1024]{};
    DWORD needed = 0;
    if (!EnumProcessModulesEx(process, mods, sizeof(mods), &needed, LIST_MODULES_ALL) ||
        needed < sizeof(HMODULE)) {
        return 0;
    }
    char name_buf[MAX_PATH]{};
    if (GetModuleBaseNameA(process, mods[0], name_buf, sizeof(name_buf)) > 0) {
        out_name = name_buf;
    }
    return reinterpret_cast<uintptr_t>(mods[0]);
}

bool GameMemory::attach(const BotConfig& config) {
    detach();

    // 1. Prefer Perfect World's standard window class (ElementClient Window)
    if (!config.window_class.empty()) {
        hwnd_ = FindWindowA(config.window_class.c_str(), nullptr);
    }
    // 2. Try exact configured window title
    if (!hwnd_ && !config.window_title.empty()) {
        hwnd_ = FindWindowA(nullptr, config.window_title.c_str());
    }
    // 3. Try partial window title match (e.g., "Perfect World International")
    if (!hwnd_ && !config.window_title.empty()) {
        hwnd_ = find_window_by_partial_title(config.window_title);
    }

    if (hwnd_) {
        GetWindowThreadProcessId(hwnd_, &pid_);
    } else {
        // 4. Fallback to process name search (x64 then x86)
        pid_ = find_pid_by_name(config.process_name);
        if (pid_ == 0) {
            pid_ = find_pid_by_name(config.fallback_process_name);
        }
        if (pid_ != 0) {
            hwnd_ = find_window_for_pid(pid_);
        }
    }

    if (pid_ == 0 && !hwnd_) {
        logger::error("Unable to locate Perfect World client window or process.");
        return false;
    }

    process_ = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid_);
    if (!process_) {
        logger::warn("Found window for PID " + std::to_string(pid_) +
                     ", but OpenProcess() failed (error " + std::to_string(GetLastError()) +
                     "). Run as Administrator for memory mode.");
        return has_window();
    }

    BOOL is_wow64 = FALSE;
    if (IsWow64Process(process_, &is_wow64)) {
        target_is_32bit_ = (is_wow64 == TRUE);
    }

    module_base_ = get_main_module_base(process_, process_image_);
    if (module_base_ == 0) {
        logger::warn("Found PID " + std::to_string(pid_) + " (" +
                     (target_is_32bit_ ? "32-bit" : "64-bit") +
                     "), but EnumProcessModulesEx() failed (error " + std::to_string(GetLastError()) + ").");
        return has_window();
    }

    std::ostringstream info_oss;
    info_oss << "Client detected: PID " << pid_
             << " | Module: " << (process_image_.empty() ? "unknown" : process_image_)
             << " (" << (target_is_32bit_ ? "32-bit" : "64-bit") << ")"
             << " | Base: 0x" << std::hex << module_base_;
    logger::info(info_oss.str());

    if (refresh_character_pointer(config.offsets)) {
        std::ostringstream oss;
        oss << "Full Memory Mode ready | CharStruct: 0x" << std::hex << char_struct_addr_;
        logger::success(oss.str());
        return true;
    }

    if (has_window() && config.allow_macro_fallback) {
        logger::warn("Memory offsets in config.ini did not match this server/patch. "
                     "Attached in Window-Only (Macro) Mode — Auto-Farm (Option 1) is ready to run!");
        return true;
    }

    logger::warn("Attached to PID " + std::to_string(pid_) +
                 ", but failed to resolve character pointer. Check [offsets] in config.ini for your server.");
    return false;
}

bool GameMemory::refresh_character_pointer(const BotOffsets& offsets) {
    uintptr_t current = 0;
    if (!read_pointer(module_base_ + offsets.base, current) || current == 0) {
        std::ostringstream oss;
        oss << "Pointer chain step 0 failed at Base+0x" << std::hex << offsets.base
            << " (value=0x" << current << ", err=" << std::dec << GetLastError() << ").";
        logger::warn(oss.str());
        char_struct_addr_ = 0;
        return false;
    }

    for (size_t i = 0; i < offsets.pointer_chain.size(); ++i) {
        const uintptr_t next_addr = current + offsets.pointer_chain[i];
        uintptr_t deref = 0;
        if (!read_pointer(next_addr, deref) || deref == 0) {
            std::ostringstream oss;
            oss << "Pointer chain step " << (i + 1) << " failed at 0x" << std::hex << current
                << "+0x" << offsets.pointer_chain[i]
                << " (value=0x" << deref << ", err=" << std::dec << GetLastError() << ").";
            logger::warn(oss.str());
            char_struct_addr_ = 0;
            return false;
        }
        current = deref;
    }

    char_struct_addr_ = current;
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
