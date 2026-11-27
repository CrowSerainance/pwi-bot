#include "input.hpp"

#include <chrono>

InputController::InputController(HWND hwnd, InputMode mode, int hold_ms)
    : hwnd_(hwnd), mode_(mode), hold_ms_(hold_ms > 0 ? hold_ms : 15) {}

void InputController::set_window(HWND hwnd) {
    hwnd_ = hwnd;
}

void InputController::set_mode(InputMode mode, int hold_ms) {
    mode_ = mode;
    hold_ms_ = hold_ms > 0 ? hold_ms : 10;
}

void InputController::set_mode_from_string(const std::string& mode_name, int hold_ms) {
    if (mode_name == "sendinput") {
        set_mode(InputMode::SendInputMode, hold_ms);
    } else if (mode_name == "sendmessage") {
        set_mode(InputMode::SendMessageMode, hold_ms);
    } else {
        set_mode(InputMode::PostMessageMode, hold_ms);
    }
}

const char* InputController::mode_label() const {
    switch (mode_) {
        case InputMode::SendInputMode: return "sendinput";
        case InputMode::SendMessageMode: return "sendmessage";
        default: return "postmessage";
    }
}

bool InputController::is_extended_vk(BYTE vk) {
    switch (vk) {
        case VK_INSERT:
        case VK_DELETE:
        case VK_HOME:
        case VK_END:
        case VK_PRIOR:
        case VK_NEXT:
        case VK_LEFT:
        case VK_RIGHT:
        case VK_UP:
        case VK_DOWN:
            return true;
        default:
            return false;
    }
}

LPARAM InputController::make_lparam(BYTE vk, bool key_up) {
    const UINT scan = MapVirtualKeyA(vk, MAPVK_VK_TO_VSC);
    DWORD lp = 1u | ((scan & 0xFFu) << 16);
    if (is_extended_vk(vk)) {
        lp |= (1u << 24);
    }
    if (key_up) {
        lp |= (1u << 30) | (1u << 31);
    }
    return static_cast<LPARAM>(lp);
}

void InputController::send_hardware_key(BYTE vk, bool key_up) const {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = 0;
    in.ki.wScan = static_cast<WORD>(MapVirtualKeyA(vk, MAPVK_VK_TO_VSC));
    in.ki.dwFlags = KEYEVENTF_SCANCODE | (is_extended_vk(vk) ? KEYEVENTF_EXTENDEDKEY : 0) |
                    (key_up ? KEYEVENTF_KEYUP : 0);
    SendInput(1, &in, sizeof(INPUT));
}

void InputController::tap_key(BYTE vk) const {
    if (!hwnd_ || !IsWindow(hwnd_)) return;

    if (mode_ == InputMode::SendInputMode) {
        if (GetForegroundWindow() != hwnd_) {
            // Only send hardware keys while the game window is focused to avoid typing into other apps
            return;
        }
        send_hardware_key(vk, false);
        Sleep(static_cast<DWORD>(hold_ms_));
        send_hardware_key(vk, true);
        return;
    }

    const LPARAM lp_down = make_lparam(vk, false);
    const LPARAM lp_up = make_lparam(vk, true);

    if (mode_ == InputMode::PostMessageMode) {
        PostMessageA(hwnd_, WM_KEYDOWN, vk, lp_down);
        Sleep(static_cast<DWORD>(hold_ms_));
        PostMessageA(hwnd_, WM_KEYUP, vk, lp_up);
    } else {
        SendMessageA(hwnd_, WM_KEYDOWN, vk, lp_down);
        Sleep(static_cast<DWORD>(hold_ms_));
        SendMessageA(hwnd_, WM_KEYUP, vk, lp_up);
    }
}

void InputController::hold_key_ms(BYTE vk, int duration_ms) const {
    if (!hwnd_ || !IsWindow(hwnd_) || duration_ms <= 0) return;

    const auto start = std::chrono::steady_clock::now();
    if (mode_ == InputMode::SendInputMode) {
        if (GetForegroundWindow() != hwnd_) return;
        send_hardware_key(vk, false);
        Sleep(static_cast<DWORD>(duration_ms));
        send_hardware_key(vk, true);
        return;
    }

    const LPARAM lp_down = make_lparam(vk, false);
    const LPARAM lp_up = make_lparam(vk, true);

    while (std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now() - start)
               .count() < duration_ms) {
        if (mode_ == InputMode::PostMessageMode) {
            PostMessageA(hwnd_, WM_KEYDOWN, vk, lp_down);
        } else {
            SendMessageA(hwnd_, WM_KEYDOWN, vk, lp_down);
        }
        Sleep(50);
    }

    if (mode_ == InputMode::PostMessageMode) {
        PostMessageA(hwnd_, WM_KEYUP, vk, lp_up);
    } else {
        SendMessageA(hwnd_, WM_KEYUP, vk, lp_up);
    }
}

void InputController::perform_unstuck_maneuver() const {
    // Adapted from PwK-main unstuck sequence: W (2s) -> D (2s) -> A (2s)
    hold_key_ms(0x57, 2000); // 'W'
    hold_key_ms(0x44, 2000); // 'D'
    hold_key_ms(0x41, 2000); // 'A'
}
