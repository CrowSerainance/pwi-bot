#include "input.hpp"

#include <chrono>
#include <thread>

InputController::InputController(HWND hwnd, bool use_post_message, int hold_ms)
    : hwnd_(hwnd), use_post_message_(use_post_message), hold_ms_(hold_ms) {}

void InputController::set_window(HWND hwnd) {
    hwnd_ = hwnd;
}

void InputController::set_mode(bool use_post_message, int hold_ms) {
    use_post_message_ = use_post_message;
    hold_ms_ = hold_ms > 0 ? hold_ms : 10;
}

void InputController::tap_key(BYTE vk) const {
    if (!hwnd_ || !IsWindow(hwnd_)) return;

    const UINT scan = MapVirtualKeyA(vk, MAPVK_VK_TO_VSC);
    const LPARAM lparam_down = static_cast<LPARAM>(1 | (scan << 16));
    const LPARAM lparam_up = static_cast<LPARAM>(1 | (scan << 16) | (1u << 30) | (1u << 31));

    if (use_post_message_) {
        PostMessageA(hwnd_, WM_KEYDOWN, vk, lparam_down);
        Sleep(static_cast<DWORD>(hold_ms_));
        PostMessageA(hwnd_, WM_KEYUP, vk, lparam_up);
    } else {
        SendMessageA(hwnd_, WM_KEYDOWN, vk, lparam_down);
        Sleep(static_cast<DWORD>(hold_ms_));
        SendMessageA(hwnd_, WM_KEYUP, vk, lparam_up);
    }
}

void InputController::hold_key_ms(BYTE vk, int duration_ms) const {
    if (!hwnd_ || !IsWindow(hwnd_) || duration_ms <= 0) return;

    const UINT scan = MapVirtualKeyA(vk, MAPVK_VK_TO_VSC);
    const LPARAM lparam_down = static_cast<LPARAM>(1 | (scan << 16));
    const LPARAM lparam_up = static_cast<LPARAM>(1 | (scan << 16) | (1u << 30) | (1u << 31));

    const auto start = std::chrono::steady_clock::now();
    while (std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now() - start)
               .count() < duration_ms) {
        if (use_post_message_) {
            PostMessageA(hwnd_, WM_KEYDOWN, vk, lparam_down);
        } else {
            SendMessageA(hwnd_, WM_KEYDOWN, vk, lparam_down);
        }
        Sleep(50);
    }

    if (use_post_message_) {
        PostMessageA(hwnd_, WM_KEYUP, vk, lparam_up);
    } else {
        SendMessageA(hwnd_, WM_KEYUP, vk, lparam_up);
    }
}

void InputController::perform_unstuck_maneuver() const {
    // Adapted from PwK-main unstuck sequence: W (2s) -> D (2s) -> A (2s)
    hold_key_ms(0x57, 2000); // 'W'
    hold_key_ms(0x44, 2000); // 'D'
    hold_key_ms(0x41, 2000); // 'A'
}
