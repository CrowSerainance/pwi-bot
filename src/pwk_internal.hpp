#pragma once

// Preserved low-level memory patching & hook utilities consolidated from PwK-main.
// External x64 mode does not require injection; these helpers are kept unified here
// for advanced users building an optional in-process x86 DLL target.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdint>
#include <cstring>

namespace pwk_internal {

inline void patch_bytes(BYTE* destination, const BYTE* source, size_t size) {
    if (!destination || !source || size == 0) return;
    DWORD old_protect = 0;
    VirtualProtect(destination, size, PAGE_EXECUTE_READWRITE, &old_protect);
    std::memcpy(destination, source, size);
    VirtualProtect(destination, size, old_protect, &old_protect);
}

inline void nop_bytes(BYTE* destination, size_t size) {
    if (!destination || size == 0) return;
    DWORD old_protect = 0;
    VirtualProtect(destination, size, PAGE_EXECUTE_READWRITE, &old_protect);
    std::memset(destination, 0x90, size);
    VirtualProtect(destination, size, old_protect, &old_protect);
}

#if defined(_M_IX86)
inline bool detour_x86(BYTE* to_hook, BYTE* jump_to, size_t length, BYTE* restore_buffer = nullptr) {
    if (!to_hook || !jump_to || length < 5) return false;
    DWORD old_protect = 0;
    VirtualProtect(to_hook, length, PAGE_EXECUTE_READWRITE, &old_protect);
    if (restore_buffer) {
        std::memcpy(restore_buffer, to_hook, length);
    }
    std::memset(to_hook, 0x90, length);
    const uintptr_t rel = static_cast<uintptr_t>(jump_to - to_hook - 5);
    *to_hook = 0xE9;
    *reinterpret_cast<uintptr_t*>(to_hook + 1) = rel;
    VirtualProtect(to_hook, length, old_protect, &old_protect);
    return true;
}
#endif

} // namespace pwk_internal
