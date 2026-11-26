#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

class InputController {
public:
    explicit InputController(HWND hwnd = nullptr, bool use_post_message = true, int hold_ms = 15);

    void set_window(HWND hwnd);
    void set_mode(bool use_post_message, int hold_ms);

    void tap_key(BYTE vk) const;
    void hold_key_ms(BYTE vk, int duration_ms) const;

    // PwK-style unstuck maneuver (W -> D -> A)
    void perform_unstuck_maneuver() const;

private:
    HWND hwnd_ = nullptr;
    bool use_post_message_ = true;
    int hold_ms_ = 15;
};
