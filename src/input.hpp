#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <string>

enum class InputMode {
    PostMessageMode,
    SendMessageMode,
    SendInputMode
};

class InputController {
public:
    explicit InputController(HWND hwnd = nullptr,
                             InputMode mode = InputMode::PostMessageMode,
                             int hold_ms = 15);

    void set_window(HWND hwnd);
    void set_mode(InputMode mode, int hold_ms);
    void set_mode_from_string(const std::string& mode_name, int hold_ms);
    const char* mode_label() const;

    void tap_key(BYTE vk) const;
    void hold_key_ms(BYTE vk, int duration_ms) const;

    // PwK-style unstuck maneuver (W -> D -> A)
    void perform_unstuck_maneuver() const;

private:
    static bool is_extended_vk(BYTE vk);
    static LPARAM make_lparam(BYTE vk, bool key_up);
    void send_hardware_key(BYTE vk, bool key_up) const;

    HWND hwnd_ = nullptr;
    InputMode mode_ = InputMode::PostMessageMode;
    int hold_ms_ = 15;
};
