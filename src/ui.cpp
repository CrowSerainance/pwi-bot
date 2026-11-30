#include "ui.hpp"
#include "logger.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <richedit.h>
#include <shellapi.h>
#include <uxtheme.h>

#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

#include <algorithm>
#include <cstdio>
#include <deque>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace Gdiplus;

constexpr UINT WM_APP_LOG = WM_APP + 101;
constexpr UINT_PTR TIMER_TELEMETRY = 1;

enum ControlId : int {
    ID_BTN_REATTACH = 1001,
    ID_BTN_RELOAD = 1002,
    ID_BTN_PINTOP = 1003,
    ID_BTN_START_STOP = 1004,
    ID_BTN_PAUSE = 1005,
    ID_BTN_TEST_LOOT = 1006,
    ID_BTN_SOLVE_TRIVIA = 1007,
    ID_BTN_COPY_TRIVIA = 1008,
    ID_BTN_OPEN_INI = 1009,
    ID_BTN_MOBLIST = 1010,
    ID_BTN_CLEAR_LOG = 1011,
    ID_BTN_SAVE_APPLY = 1012,

    ID_EDIT_TRIVIA = 2001,
    ID_EDIT_KEY_LOOT = 2002,
    ID_EDIT_KEY_TARGET = 2003,
    ID_EDIT_KEY_CLEAR = 2004,
    ID_EDIT_ATTACK_KEYS = 2005,
    ID_EDIT_PRE_LOOT = 2006,
    ID_EDIT_LOOT_DELAY = 2007,
    ID_EDIT_LOOT_TAPS = 2008,
    ID_EDIT_POST_LOOT = 2009,
    ID_EDIT_ATTACK_DELAY = 2010,
    ID_EDIT_MACRO_HITS = 2011,
    ID_EDIT_STUCK_SEC = 2012,
    ID_COMBO_INPUT_MODE = 2013,
    ID_EDIT_WINDOW_TITLE = 2014,

    ID_CHK_CLEAR_BEFORE_LOOT = 3001,
    ID_CHK_LOOT_BEFORE_TAB = 3002,
    ID_CHK_STOP_ON_DEATH = 3003,
    ID_CHK_ENABLE_BEEP = 3004,

    ID_RICH_LOG = 4001
};

enum class ButtonStyle {
    PrimaryGold,
    DangerCrimson,
    TealAccent,
    AmberAccent,
    SecondaryDark,
    HeaderChip,
    HeaderChipActive
};

struct PendingLog {
    logger::Level level;
    std::string timestamp;
    std::string message;
};

struct UiState {
    PWIBot* bot = nullptr;
    std::string config_path;
    HWND hwnd = nullptr;
    float dpi_scale = 1.0f;

    bool always_on_top = false;
    BotTelemetry last_telemetry{};
    std::string trivia_expr;
    std::string trivia_answer = "--";

    HFONT font_ui = nullptr;
    HFONT font_ui_bold = nullptr;
    HFONT font_edit = nullptr;
    HFONT font_mono = nullptr;
    HBRUSH brush_bg = nullptr;
    HBRUSH brush_card = nullptr;
    HBRUSH brush_input = nullptr;
    HICON icon_big = nullptr;
    HICON icon_small = nullptr;

    HWND btn_reattach = nullptr;
    HWND btn_reload = nullptr;
    HWND btn_pintop = nullptr;
    HWND btn_start_stop = nullptr;
    HWND btn_pause = nullptr;
    HWND btn_test_loot = nullptr;
    HWND btn_solve = nullptr;
    HWND btn_copy_trivia = nullptr;
    HWND btn_open_ini = nullptr;
    HWND btn_moblist = nullptr;
    HWND btn_clear_log = nullptr;
    HWND btn_save_apply = nullptr;

    HWND edit_trivia = nullptr;
    HWND edit_key_loot = nullptr;
    HWND edit_key_target = nullptr;
    HWND edit_key_clear = nullptr;
    HWND edit_attack_keys = nullptr;
    HWND edit_pre_loot = nullptr;
    HWND edit_loot_delay = nullptr;
    HWND edit_loot_taps = nullptr;
    HWND edit_post_loot = nullptr;
    HWND edit_attack_delay = nullptr;
    HWND edit_macro_hits = nullptr;
    HWND edit_stuck_sec = nullptr;
    HWND combo_input_mode = nullptr;
    HWND edit_window_title = nullptr;

    HWND chk_clear_before_loot = nullptr;
    HWND chk_loot_before_tab = nullptr;
    HWND chk_stop_on_death = nullptr;
    HWND chk_enable_beep = nullptr;
    HWND rich_log = nullptr;

    bool chk_clear_val = true;
    bool chk_before_tab_val = false;
    bool chk_stop_death_val = true;
    bool chk_beep_val = true;

    int hovered_btn_id = 0;

    std::mutex log_mutex;
    std::deque<PendingLog> log_queue;

    int s(int px) const {
        return static_cast<int>(px * dpi_scale + 0.5f);
    }
};

std::wstring to_wide(const std::string& utf8) {
    if (utf8.empty()) return L"";
    const int needed = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    if (needed <= 1) return L"";
    std::wstring w(static_cast<size_t>(needed - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &w[0], needed);
    return w;
}

std::string get_edit_text(HWND h) {
    const int len = GetWindowTextLengthA(h);
    if (len <= 0) return "";
    std::string buf(static_cast<size_t>(len + 1), '\0');
    GetWindowTextA(h, &buf[0], len + 1);
    buf.resize(static_cast<size_t>(len));
    return buf;
}

int get_edit_int(HWND h, int fallback) {
    try {
        return std::stoi(get_edit_text(h), nullptr, 0);
    } catch (...) {
        return fallback;
    }
}

void add_rounded_rect(GraphicsPath& path, float x, float y, float w, float h, float r) {
    const float d = r * 2.0f;
    path.AddArc(x, y, d, d, 180.0f, 90.0f);
    path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void fill_rounded_rect(Graphics& g, float x, float y, float w, float h, float r, Color fill, Color border, float border_w = 1.0f) {
    GraphicsPath path;
    add_rounded_rect(path, x, y, w, h, r);
    SolidBrush sb(fill);
    g.FillPath(&sb, &path);
    if (border_w > 0.0f && border.GetA() > 0) {
        Pen pen(border, border_w);
        g.DrawPath(&pen, &path);
    }
}

void draw_emblem(Graphics& g, float x, float y, float size) {
    // Obsidian badge with Imperial Gold outer diamond and Celestial Teal core
    fill_rounded_rect(g, x, y, size, size, size * 0.24f, Color(255, 22, 28, 38), Color(255, 212, 175, 55), 1.4f);

    const float cx = x + size * 0.5f;
    const float cy = y + size * 0.5f;
    const float r_out = size * 0.34f;
    const float r_in = size * 0.14f;

    PointF diamond[4] = {
        {cx, cy - r_out},
        {cx + r_out * 0.85f, cy},
        {cx, cy + r_out},
        {cx - r_out * 0.85f, cy}
    };
    LinearGradientBrush gold_brush(PointF(x, y), PointF(x + size, y + size),
                                   Color(255, 245, 210, 102), Color(255, 194, 146, 36));
    g.FillPolygon(&gold_brush, diamond, 4);

    PointF inner[4] = {
        {cx, cy - r_in},
        {cx + r_in * 0.85f, cy},
        {cx, cy + r_in},
        {cx - r_in * 0.85f, cy}
    };
    SolidBrush core_brush(Color(255, 45, 212, 191));
    g.FillPolygon(&core_brush, inner, 4);
}

HICON create_app_icon(int size) {
    Bitmap bmp(size, size, PixelFormat32bppARGB);
    Graphics g(&bmp);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.Clear(Color(0, 0, 0, 0));
    draw_emblem(g, 1.0f, 1.0f, static_cast<float>(size - 2));
    HICON hicon = nullptr;
    bmp.GetHICON(&hicon);
    return hicon;
}

std::wstring format_uptime(long long sec) {
    const long long h = sec / 3600;
    const long long m = (sec % 3600) / 60;
    const long long s = sec % 60;
    wchar_t buf[32]{};
    swprintf_s(buf, L"%02lld:%02lld:%02lld", h, m, s);
    return buf;
}

void draw_text_gdi(Graphics& g, const std::wstring& text, const Font& font, Color color,
                   float x, float y, float w, float h,
                   StringAlignment h_align = StringAlignmentNear,
                   StringAlignment v_align = StringAlignmentCenter) {
    SolidBrush brush(color);
    StringFormat fmt;
    fmt.SetAlignment(h_align);
    fmt.SetLineAlignment(v_align);
    fmt.SetTrimming(StringTrimmingEllipsisCharacter);
    fmt.SetFormatFlags(StringFormatFlagsNoWrap);
    RectF rect(x, y, w, h);
    g.DrawString(text.c_str(), -1, &font, rect, &fmt, &brush);
}

void append_colored_log(HWND rich_log, const PendingLog& entry) {
    if (!rich_log) return;

    COLORREF color = RGB(203, 213, 225);
    const char* tag = "INFO ";
    switch (entry.level) {
        case logger::Level::Success: color = RGB(74, 222, 128); tag = "OK   "; break;
        case logger::Level::Cyan:    color = RGB(45, 212, 191); tag = "LOOT "; break;
        case logger::Level::Purple:  color = RGB(192, 132, 252); tag = "STAT "; break;
        case logger::Level::Warn:    color = RGB(251, 191, 36); tag = "WARN "; break;
        case logger::Level::Error:   color = RGB(248, 113, 113); tag = "ERR  "; break;
        default: break;
    }

    const int len = GetWindowTextLengthW(rich_log);
    if (len > 28000) {
        SendMessageW(rich_log, EM_SETSEL, 0, 8000);
        SendMessageW(rich_log, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(L""));
    }

    const int end = GetWindowTextLengthW(rich_log);
    SendMessageW(rich_log, EM_SETSEL, end, end);

    CHARFORMAT2W cf{};
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_COLOR;
    cf.crTextColor = RGB(100, 116, 139);
    SendMessageW(rich_log, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
    const std::wstring ts_w = L"[" + to_wide(entry.timestamp) + L"] ";
    SendMessageW(rich_log, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(ts_w.c_str()));

    cf.crTextColor = color;
    SendMessageW(rich_log, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
    const std::wstring msg_w = to_wide(std::string(tag) + entry.message + "\r\n");
    SendMessageW(rich_log, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(msg_w.c_str()));

    SendMessageW(rich_log, WM_VSCROLL, SB_BOTTOM, 0);
}

void populate_controls_from_config(UiState& st, const BotConfig& cfg) {
    SetWindowTextA(st.edit_key_loot, BotConfig::vk_name(cfg.key_loot).c_str());
    SetWindowTextA(st.edit_key_target, BotConfig::vk_name(cfg.key_target).c_str());
    SetWindowTextA(st.edit_key_clear, BotConfig::vk_name(cfg.key_clear_target).c_str());
    SetWindowTextA(st.edit_attack_keys, BotConfig::format_vk_list(cfg.attack_keys).c_str());
    SetWindowTextA(st.edit_pre_loot, std::to_string(cfg.pre_loot_delay_ms).c_str());
    SetWindowTextA(st.edit_loot_delay, std::to_string(cfg.loot_delay_ms).c_str());
    SetWindowTextA(st.edit_loot_taps, std::to_string(cfg.loot_iterations).c_str());
    SetWindowTextA(st.edit_post_loot, std::to_string(cfg.post_loot_delay_ms).c_str());
    SetWindowTextA(st.edit_attack_delay, std::to_string(cfg.attack_delay_ms).c_str());
    SetWindowTextA(st.edit_macro_hits, std::to_string(cfg.macro_attack_hits).c_str());
    SetWindowTextA(st.edit_stuck_sec, std::to_string(cfg.stuck_timeout_sec).c_str());
    SetWindowTextA(st.edit_window_title, cfg.window_title.c_str());

    int mode_idx = 0;
    if (cfg.input_mode == "sendmessage") mode_idx = 1;
    else if (cfg.input_mode == "sendinput") mode_idx = 2;
    SendMessageW(st.combo_input_mode, CB_SETCURSEL, mode_idx, 0);

    st.chk_clear_val = cfg.clear_target_before_loot;
    st.chk_before_tab_val = cfg.loot_before_first_target;
    st.chk_stop_death_val = cfg.stop_on_death;
    st.chk_beep_val = cfg.enable_beep;
    InvalidateRect(st.chk_clear_before_loot, nullptr, FALSE);
    InvalidateRect(st.chk_loot_before_tab, nullptr, FALSE);
    InvalidateRect(st.chk_stop_on_death, nullptr, FALSE);
    InvalidateRect(st.chk_enable_beep, nullptr, FALSE);
}

void save_and_apply_from_ui(UiState& st) {
    BotConfig cfg = st.bot->config();

    cfg.key_loot = BotConfig::parse_vk(get_edit_text(st.edit_key_loot), cfg.key_loot);
    cfg.key_target = BotConfig::parse_vk(get_edit_text(st.edit_key_target), cfg.key_target);
    cfg.key_clear_target = BotConfig::parse_vk(get_edit_text(st.edit_key_clear), cfg.key_clear_target);
    cfg.attack_keys = BotConfig::parse_vk_list_str(get_edit_text(st.edit_attack_keys), cfg.attack_keys);
    if (!cfg.attack_keys.empty()) {
        cfg.key_attack = cfg.attack_keys.front();
    }

    cfg.pre_loot_delay_ms = (std::max)(0, get_edit_int(st.edit_pre_loot, cfg.pre_loot_delay_ms));
    cfg.loot_delay_ms = (std::max)(100, get_edit_int(st.edit_loot_delay, cfg.loot_delay_ms));
    cfg.loot_iterations = (std::max)(0, get_edit_int(st.edit_loot_taps, cfg.loot_iterations));
    cfg.post_loot_delay_ms = (std::max)(0, get_edit_int(st.edit_post_loot, cfg.post_loot_delay_ms));
    cfg.attack_delay_ms = (std::max)(100, get_edit_int(st.edit_attack_delay, cfg.attack_delay_ms));
    cfg.macro_attack_hits = (std::max)(1, get_edit_int(st.edit_macro_hits, cfg.macro_attack_hits));
    cfg.stuck_timeout_sec = (std::max)(5, get_edit_int(st.edit_stuck_sec, cfg.stuck_timeout_sec));

    const std::string title = get_edit_text(st.edit_window_title);
    if (!title.empty()) cfg.window_title = title;

    const LRESULT sel = SendMessageW(st.combo_input_mode, CB_GETCURSEL, 0, 0);
    if (sel == 1) cfg.input_mode = "sendmessage";
    else if (sel == 2) cfg.input_mode = "sendinput";
    else cfg.input_mode = "postmessage";

    cfg.clear_target_before_loot = st.chk_clear_val;
    cfg.loot_before_first_target = st.chk_before_tab_val;
    cfg.stop_on_death = st.chk_stop_death_val;
    cfg.enable_beep = st.chk_beep_val;

    st.bot->update_config(cfg);
    if (cfg.save_to_file(st.config_path)) {
        logger::success("Saved & applied settings to " + st.config_path + ".");
        st.bot->print_active_settings();
    } else {
        logger::error("Applied settings in memory, but failed to write " + st.config_path + ".");
    }
    populate_controls_from_config(st, cfg);
    InvalidateRect(st.hwnd, nullptr, FALSE);
}

void copy_text_to_clipboard(HWND owner, const std::string& text) {
    if (text.empty() || text == "--") return;
    if (!OpenClipboard(owner)) return;
    EmptyClipboard();
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1);
    if (hg) {
        void* p = GlobalLock(hg);
        if (p) {
            std::memcpy(p, text.c_str(), text.size() + 1);
            GlobalUnlock(hg);
            SetClipboardData(CF_TEXT, hg);
        } else {
            GlobalFree(hg);
        }
    }
    CloseClipboard();
}

ButtonStyle style_for_button(const UiState& st, int id) {
    switch (id) {
        case ID_BTN_START_STOP:
            return st.last_telemetry.running ? ButtonStyle::DangerCrimson : ButtonStyle::PrimaryGold;
        case ID_BTN_PAUSE:
            return st.last_telemetry.paused ? ButtonStyle::AmberAccent : ButtonStyle::SecondaryDark;
        case ID_BTN_TEST_LOOT:
        case ID_BTN_SOLVE_TRIVIA:
        case ID_BTN_SAVE_APPLY:
            return ButtonStyle::TealAccent;
        case ID_BTN_PINTOP:
            return st.always_on_top ? ButtonStyle::HeaderChipActive : ButtonStyle::HeaderChip;
        case ID_BTN_REATTACH:
        case ID_BTN_RELOAD:
            return ButtonStyle::HeaderChip;
        default:
            return ButtonStyle::SecondaryDark;
    }
}

void draw_owner_button(const UiState& st, const DRAWITEMSTRUCT* dis) {
    const int id = static_cast<int>(dis->CtlID);
    const RECT rc = dis->rcItem;
    const int w = rc.right - rc.left;
    const int h = rc.bottom - rc.top;

    // Double-buffered GDI+ rendering for zero flicker
    HDC memDC = CreateCompatibleDC(dis->hDC);
    HBITMAP memBmp = CreateCompatibleBitmap(dis->hDC, w, h);
    HGDIOBJ oldBmp = SelectObject(memDC, memBmp);

    {
        Graphics g(memDC);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

        if (id >= ID_CHK_CLEAR_BEFORE_LOOT && id <= ID_CHK_ENABLE_BEEP) {
            g.Clear(Color(255, 22, 27, 37));
            bool checked = false;
            if (id == ID_CHK_CLEAR_BEFORE_LOOT) checked = st.chk_clear_val;
            else if (id == ID_CHK_LOOT_BEFORE_TAB) checked = st.chk_before_tab_val;
            else if (id == ID_CHK_STOP_ON_DEATH) checked = st.chk_stop_death_val;
            else if (id == ID_CHK_ENABLE_BEEP) checked = st.chk_beep_val;

            const bool hovered = (st.hovered_btn_id == id);
            const float box = static_cast<float>(st.s(16));
            const float bx = 1.0f;
            const float by = (static_cast<float>(h) - box) * 0.5f;

            const Color box_fill = checked ? Color(255, 17, 94, 89) : Color(255, 14, 19, 28);
            const Color box_bd = checked ? Color(255, 45, 212, 191)
                                         : (hovered ? Color(255, 100, 116, 139) : Color(255, 51, 65, 85));
            fill_rounded_rect(g, bx, by, box, box, static_cast<float>(st.s(4)), box_fill, box_bd, 1.2f);

            if (checked) {
                Pen chk_pen(Color(255, 240, 253, 250), 2.0f);
                chk_pen.SetStartCap(LineCapRound);
                chk_pen.SetEndCap(LineCapRound);
                chk_pen.SetLineJoin(LineJoinRound);
                PointF pts[3] = {
                    {bx + box * 0.24f, by + box * 0.52f},
                    {bx + box * 0.44f, by + box * 0.72f},
                    {bx + box * 0.78f, by + box * 0.28f}
                };
                g.DrawLines(&chk_pen, pts, 3);
            }

            wchar_t caption[128]{};
            GetWindowTextW(dis->hwndItem, caption, 128);
            FontFamily ff(L"Segoe UI");
            Font font(&ff, 8.75f, FontStyleRegular, UnitPoint);
            draw_text_gdi(g, caption, font, Color(255, 216, 224, 236),
                          bx + box + static_cast<float>(st.s(8)), 0.0f,
                          static_cast<float>(w) - (bx + box + static_cast<float>(st.s(10))),
                          static_cast<float>(h), StringAlignmentNear, StringAlignmentCenter);

            BitBlt(dis->hDC, rc.left, rc.top, w, h, memDC, 0, 0, SRCCOPY);
            SelectObject(memDC, oldBmp);
            DeleteObject(memBmp);
            DeleteDC(memDC);
            return;
        }

        const bool is_header = (id == ID_BTN_REATTACH || id == ID_BTN_RELOAD || id == ID_BTN_PINTOP);
        g.Clear(is_header ? Color(255, 13, 18, 28) : Color(255, 22, 27, 37));

        const bool pressed = (dis->itemState & ODS_SELECTED) != 0;
        const bool disabled = (dis->itemState & ODS_DISABLED) != 0;
        const bool hovered = (st.hovered_btn_id == id) && !disabled;

        Color fill(255, 31, 41, 55);
        Color border(255, 51, 65, 85);
        Color text_col(255, 226, 232, 240);

        switch (style_for_button(st, id)) {
            case ButtonStyle::PrimaryGold:
                fill = pressed ? Color(255, 184, 146, 36)
                               : (hovered ? Color(255, 236, 198, 86) : Color(255, 212, 175, 55));
                border = Color(255, 245, 215, 118);
                text_col = Color(255, 11, 15, 23);
                break;
            case ButtonStyle::DangerCrimson:
                fill = pressed ? Color(255, 153, 27, 27)
                               : (hovered ? Color(255, 239, 68, 68) : Color(255, 210, 44, 52));
                border = Color(255, 248, 113, 113);
                text_col = Color(255, 255, 255, 255);
                break;
            case ButtonStyle::TealAccent:
                fill = pressed ? Color(255, 15, 92, 88)
                               : (hovered ? Color(255, 22, 128, 121) : Color(255, 17, 94, 89));
                border = Color(255, 45, 212, 191);
                text_col = Color(255, 240, 253, 250);
                break;
            case ButtonStyle::AmberAccent:
                fill = pressed ? Color(255, 161, 98, 7)
                               : (hovered ? Color(255, 245, 158, 11) : Color(255, 217, 119, 6));
                border = Color(255, 252, 211, 77);
                text_col = Color(255, 15, 23, 42);
                break;
            case ButtonStyle::HeaderChipActive:
                fill = Color(255, 48, 39, 17);
                border = Color(255, 212, 175, 55);
                text_col = Color(255, 245, 210, 102);
                break;
            case ButtonStyle::HeaderChip:
                fill = pressed ? Color(255, 24, 33, 47)
                               : (hovered ? Color(255, 36, 48, 66) : Color(255, 24, 31, 43));
                border = hovered ? Color(255, 100, 116, 139) : Color(255, 46, 58, 76);
                text_col = Color(255, 226, 232, 240);
                break;
            case ButtonStyle::SecondaryDark:
            default:
                fill = pressed ? Color(255, 24, 31, 43)
                               : (hovered ? Color(255, 44, 56, 74) : Color(255, 30, 38, 52));
                border = hovered ? Color(255, 100, 116, 139) : Color(255, 51, 65, 85);
                text_col = Color(255, 226, 232, 240);
                break;
        }

        if (disabled) {
            fill = Color(255, 25, 31, 42);
            border = Color(255, 38, 46, 60);
            text_col = Color(255, 100, 116, 139);
        }

        fill_rounded_rect(g, 0.5f, 0.5f, static_cast<float>(w - 1), static_cast<float>(h - 1),
                          static_cast<float>(st.s(7)), fill, border, 1.0f);

        wchar_t caption[128]{};
        GetWindowTextW(dis->hwndItem, caption, 128);

        FontFamily ff(L"Segoe UI");
        const bool big_btn = (id == ID_BTN_START_STOP || id == ID_BTN_PAUSE || id == ID_BTN_TEST_LOOT);
        Font font(&ff, big_btn ? 9.5f : 8.75f,
                  (id == ID_BTN_START_STOP || id == ID_BTN_SAVE_APPLY || id == ID_BTN_TEST_LOOT)
                      ? FontStyleBold
                      : FontStyleRegular,
                  UnitPoint);
        draw_text_gdi(g, caption, font, text_col, 2.0f, 0.0f, static_cast<float>(w - 4),
                      static_cast<float>(h), StringAlignmentCenter, StringAlignmentCenter);
    }

    BitBlt(dis->hDC, rc.left, rc.top, w, h, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);
}

LRESULT CALLBACK ButtonHoverSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                         UINT_PTR, DWORD_PTR dwRefData) {
    auto* st = reinterpret_cast<UiState*>(dwRefData);
    const int id = GetDlgCtrlID(hwnd);
    if (msg == WM_MOUSEMOVE) {
        if (st->hovered_btn_id != id) {
            st->hovered_btn_id = id;
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
    } else if (msg == WM_MOUSELEAVE) {
        if (st->hovered_btn_id == id) {
            st->hovered_btn_id = 0;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

void paint_dashboard(const UiState& st, HDC hdc, const RECT& client_rc) {
    const int cw = client_rc.right - client_rc.left;
    const int ch = client_rc.bottom - client_rc.top;
    if (cw <= 0 || ch <= 0) return;

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, cw, ch);
    HGDIOBJ oldBmp = SelectObject(memDC, memBmp);

    {
        Graphics g(memDC);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

        // Obsidian canvas background
        g.Clear(Color(255, 11, 15, 23));

        auto S = [&](int px) -> float { return static_cast<float>(st.s(px)); };

        FontFamily ff_ui(L"Segoe UI");
        FontFamily ff_mono(L"Consolas");
        Font f_title(&ff_ui, 15.0f, FontStyleBold, UnitPoint);
        Font f_badge(&ff_ui, 7.5f, FontStyleBold, UnitPoint);
        Font f_sec(&ff_ui, 8.0f, FontStyleBold, UnitPoint);
        Font f_label(&ff_ui, 8.25f, FontStyleRegular, UnitPoint);
        Font f_val(&ff_ui, 11.5f, FontStyleBold, UnitPoint);
        Font f_val_sm(&ff_ui, 9.25f, FontStyleBold, UnitPoint);
        Font f_bar(&ff_ui, 8.5f, FontStyleBold, UnitPoint);
        Font f_ans(&ff_mono, 18.0f, FontStyleBold, UnitPoint);
        Font f_mono_sm(&ff_mono, 8.75f, FontStyleRegular, UnitPoint);

        // --- TOP HEADER BAR ---
        SolidBrush header_bg(Color(255, 13, 18, 28));
        g.FillRectangle(&header_bg, 0.0f, 0.0f, static_cast<float>(cw), S(66));
        Pen divider_pen(Color(255, 31, 41, 55), 1.0f);
        g.DrawLine(&divider_pen, 0.0f, S(66), static_cast<float>(cw), S(66));

        draw_emblem(g, S(20), S(15), S(36));
        draw_text_gdi(g, L"PWI-BOT", f_title, Color(255, 248, 250, 252), S(66), S(14), S(115), S(24));
        fill_rounded_rect(g, S(66), S(40), S(124), S(17), S(4),
                          Color(255, 42, 36, 19), Color(255, 178, 142, 42), 1.0f);
        draw_text_gdi(g, L"v3.0 CONSOLIDATED", f_badge, Color(255, 240, 206, 102),
                      S(66), S(40), S(124), S(17), StringAlignmentCenter, StringAlignmentCenter);

        // Live Connection Status Pill
        const BotTelemetry& tel = st.last_telemetry;
        Color pill_bg(255, 46, 20, 25), pill_bd(255, 153, 45, 55), pill_dot(255, 248, 113, 113);
        std::wstring pill_text = L"Not Attached  |  Launch Perfect World & click Re-Attach";
        if (tel.has_memory) {
            pill_bg = Color(255, 17, 45, 32);
            pill_bd = Color(255, 34, 139, 78);
            pill_dot = Color(255, 74, 222, 128);
            pill_text = L"Full Memory Mode  |  PID " + std::to_wstring(tel.pid) + L" (" +
                        (tel.target_is_32bit ? L"32-bit" : L"64-bit") + L")";
        } else if (tel.has_window) {
            pill_bg = Color(255, 14, 42, 46);
            pill_bd = Color(255, 28, 138, 132);
            pill_dot = Color(255, 45, 212, 191);
            pill_text = L"Window-Only (Macro) Mode  |  PID " + std::to_wstring(tel.pid) +
                        (tel.module_name.empty() ? L"" : L" (" + to_wide(tel.module_name) + L")");
        }
        fill_rounded_rect(g, S(220), S(18), S(506), S(30), S(15), pill_bg, pill_bd, 1.0f);
        SolidBrush dot_brush(pill_dot);
        g.FillEllipse(&dot_brush, S(234), S(29), S(8), S(8));
        draw_text_gdi(g, pill_text, f_label, Color(255, 241, 245, 249), S(250), S(18), S(468), S(30));

        // --- CARD BACKGROUNDS ---
        const Color card_bg(255, 22, 27, 37);
        const Color card_bd(255, 38, 47, 63);
        const Color tile_bg(255, 14, 19, 28);
        const Color tile_bd(255, 35, 44, 60);

        // Card 1: Command Deck (Left Top)
        fill_rounded_rect(g, S(20), S(82), S(528), S(166), S(10), card_bg, card_bd, 1.0f);
        draw_text_gdi(g, L"COMMAND DECK", f_sec, Color(255, 148, 163, 184), S(36), S(92), S(200), S(16));
        draw_text_gdi(g, L"Tap F9 Pause  \u00B7  Tap END Stop", f_label, Color(255, 100, 116, 139),
                      S(300), S(92), S(232), S(16), StringAlignmentFar);

        // 4 Mini Telemetry Tiles inside Card 1
        const std::wstring state_str = tel.sweeping_loot ? L"LOOTING"
                                       : (tel.running ? (tel.paused ? L"PAUSED" : L"FARMING") : L"IDLE");
        const Color state_col = tel.sweeping_loot ? Color(255, 45, 212, 191)
                                : (tel.running ? (tel.paused ? Color(255, 251, 191, 36) : Color(255, 74, 222, 128))
                                               : Color(255, 148, 163, 184));
        const unsigned int count_val = tel.has_memory ? tel.session_kills : tel.session_cycles;
        const std::wstring count_lbl = tel.has_memory ? L"KILLS" : L"CYCLES";
        const std::string mode_s = st.bot->config().input_mode;
        const std::wstring input_w = (mode_s == "sendinput") ? L"SENDINPUT"
                                     : (mode_s == "sendmessage" ? L"SENDMSG" : L"POSTMSG");

        struct TileInfo {
            std::wstring label;
            std::wstring value;
            Color val_color;
        } tiles[4] = {
            {L"STATUS", state_str, state_col},
            {count_lbl, std::to_wstring(count_val), Color(255, 245, 210, 102)},
            {L"UPTIME", format_uptime(tel.uptime_sec), Color(255, 226, 232, 240)},
            {L"INPUT", input_w, Color(255, 45, 212, 191)},
        };
        for (int i = 0; i < 4; ++i) {
            const float tx = S(36 + i * 126);
            fill_rounded_rect(g, tx, S(172), S(118), S(60), S(8), tile_bg, tile_bd, 1.0f);
            draw_text_gdi(g, tiles[i].label, f_badge, Color(255, 100, 116, 139),
                          tx + S(10), S(180), S(98), S(14));
            draw_text_gdi(g, tiles[i].value, f_val, tiles[i].val_color,
                          tx + S(10), S(198), S(98), S(26));
        }

        // Card 2: Character Telemetry (Left Middle)
        fill_rounded_rect(g, S(20), S(264), S(528), S(196), S(10), card_bg, card_bd, 1.0f);
        draw_text_gdi(g, L"CHARACTER TELEMETRY", f_sec, Color(255, 148, 163, 184), S(36), S(276), S(220), S(16));
        const wchar_t* telem_badge = tel.has_memory ? L"LIVE MEMORY"
                                                    : (tel.has_window ? L"MACRO MODE" : L"DISCONNECTED");
        const Color telem_col = tel.has_memory ? Color(255, 74, 222, 128)
                                               : (tel.has_window ? Color(255, 45, 212, 191)
                                                                 : Color(255, 148, 163, 184));
        draw_text_gdi(g, telem_badge, f_badge, telem_col,
                      S(380), S(276), S(152), S(16), StringAlignmentFar);

        // HP Bar
        const float bar_x = S(36), bar_w = S(496), bar_h = S(26);
        const int hp_pct = tel.has_memory ? (std::clamp)(tel.stats.hp_percent(), 0, 100) : 0;
        fill_rounded_rect(g, bar_x, S(302), bar_w, bar_h, S(6), tile_bg, tile_bd, 1.0f);
        if (hp_pct > 0) {
            const float fw = (std::max)(S(12), bar_w * (hp_pct / 100.0f));
            GraphicsPath hp_path;
            add_rounded_rect(hp_path, bar_x + 1.0f, S(302) + 1.0f, fw - 2.0f, bar_h - 2.0f, S(5));
            LinearGradientBrush hp_grad(PointF(bar_x, S(302)), PointF(bar_x + bar_w, S(302)),
                                        Color(255, 185, 28, 28), Color(255, 244, 63, 94));
            g.FillPath(&hp_grad, &hp_path);
        }
        const std::wstring hp_txt = tel.has_memory
                                        ? (L"HP  " + std::to_wstring(tel.stats.hp) + L" / " +
                                           std::to_wstring(tel.stats.max_hp) + L"  (" + std::to_wstring(hp_pct) + L"%)")
                                        : L"HP  -- / --  (Memory offsets not matched for this server)";
        draw_text_gdi(g, hp_txt, f_bar, Color(255, 248, 250, 252), bar_x + S(12), S(302), bar_w - S(24), bar_h);

        // MP Bar
        const int mp_pct = tel.has_memory ? (std::clamp)(tel.stats.mp_percent(), 0, 100) : 0;
        fill_rounded_rect(g, bar_x, S(338), bar_w, bar_h, S(6), tile_bg, tile_bd, 1.0f);
        if (mp_pct > 0) {
            const float fw = (std::max)(S(12), bar_w * (mp_pct / 100.0f));
            GraphicsPath mp_path;
            add_rounded_rect(mp_path, bar_x + 1.0f, S(338) + 1.0f, fw - 2.0f, bar_h - 2.0f, S(5));
            LinearGradientBrush mp_grad(PointF(bar_x, S(338)), PointF(bar_x + bar_w, S(338)),
                                        Color(255, 29, 78, 216), Color(255, 6, 182, 212));
            g.FillPath(&mp_grad, &mp_path);
        }
        const std::wstring mp_txt = tel.has_memory
                                        ? (L"MP  " + std::to_wstring(tel.stats.mp) + L" / " +
                                           std::to_wstring(tel.stats.max_mp) + L"  (" + std::to_wstring(mp_pct) + L"%)")
                                        : L"MP  -- / --  (Macro Mode still runs TAB / Attack / Loot cleanly)";
        draw_text_gdi(g, mp_txt, f_bar, Color(255, 248, 250, 252), bar_x + S(12), S(338), bar_w - S(24), bar_h);

        // 4 Stat Cells below bars
        wchar_t tgt_buf[32]{};
        swprintf_s(tgt_buf, L"0x%X", tel.stats.target_id);
        wchar_t pos_buf[64]{};
        swprintf_s(pos_buf, L"%.1f, %.1f, %.1f", tel.stats.position.x, tel.stats.position.y, tel.stats.position.z);

        struct StatCell {
            std::wstring k;
            std::wstring v;
            int x;
            int w;
        } cells[4] = {
            {L"LEVEL", tel.has_memory ? std::to_wstring(tel.stats.level) : L"--", 36, 86},
            {L"TARGET ID", tel.has_memory ? tgt_buf : L"--", 130, 114},
            {L"GOLD", tel.has_memory ? std::to_wstring(tel.stats.money) : L"--", 252, 112},
            {L"COORDS (X, Y, Z)", tel.has_memory ? pos_buf : L"--", 372, 160}
        };
        for (const auto& c : cells) {
            fill_rounded_rect(g, S(c.x), S(380), S(c.w), S(62), S(8), tile_bg, tile_bd, 1.0f);
            draw_text_gdi(g, c.k, f_badge, Color(255, 100, 116, 139), S(c.x + 10), S(388), S(c.w - 20), S(14));
            draw_text_gdi(g, c.v, f_val_sm, Color(255, 226, 232, 240), S(c.x + 10), S(408), S(c.w - 20), S(24));
        }

        // Card 3: Anti-Bot Math Trivia Solver & Quick Tools (Left Bottom)
        fill_rounded_rect(g, S(20), S(476), S(528), S(208), S(10), card_bg, card_bd, 1.0f);
        draw_text_gdi(g, L"ANTI-BOT MATH TRIVIA SOLVER", f_sec, Color(255, 148, 163, 184), S(36), S(488), S(260), S(16));
        draw_text_gdi(g, L"tinyexpr (PwK-main)", f_badge, Color(255, 100, 116, 139),
                      S(380), S(488), S(152), S(16), StringAlignmentFar);

        // Trivia Answer Inset Box
        fill_rounded_rect(g, S(36), S(556), S(496), S(56), S(8), tile_bg, tile_bd, 1.0f);
        const std::wstring parsed_w = st.trivia_expr.empty()
                                          ? L"Enter a chat trivia question above and press Solve"
                                          : (L"Parsed: " + to_wide(st.trivia_expr));
        draw_text_gdi(g, parsed_w, f_mono_sm, Color(255, 148, 163, 184), S(48), S(562), S(280), S(44));
        draw_text_gdi(g, L"= " + to_wide(st.trivia_answer), f_ans, Color(255, 45, 212, 191),
                      S(328), S(560), S(124), S(48), StringAlignmentFar, StringAlignmentCenter);

        // Card 4: Loot Priority & Combat Tuning (Right Top)
        fill_rounded_rect(g, S(564), S(82), S(496), S(344), S(10), card_bg, card_bd, 1.0f);
        draw_text_gdi(g, L"LOOT PRIORITY & COMBAT TUNING", f_sec, Color(255, 148, 163, 184), S(580), S(94), S(300), S(16));
        draw_text_gdi(g, L"Live-Editable", f_badge, Color(255, 45, 212, 191),
                      S(920), S(94), S(124), S(16), StringAlignmentFar);

        // Field labels for Card 4 (aligned cleanly above each edit box)
        struct FieldLabel { const wchar_t* text; int x; int y; int w; } labels[] = {
            {L"Loot Key", 580, 120, 104},
            {L"Target Key", 692, 120, 104},
            {L"Clear Key", 804, 120, 104},
            {L"Skill Rotation", 916, 120, 128},

            {L"Pre-Loot (ms)", 580, 176, 104},
            {L"Loot Delay (ms)", 692, 176, 104},
            {L"Loot Taps", 804, 176, 104},
            {L"Post-Loot (ms)", 916, 176, 128},

            {L"Attack Delay (ms)", 580, 232, 104},
            {L"Macro Hits", 692, 232, 104},
            {L"Stuck Timeout (s)", 804, 232, 104},
            {L"Input Mode", 916, 232, 128},

            {L"Game Window Title (partial match)", 580, 358, 280}
        };
        for (const auto& l : labels) {
            draw_text_gdi(g, l.text, f_label, Color(255, 148, 163, 184), S(l.x), S(l.y), S(l.w), S(16));
        }

        // Rounded obsidian frames around borderless Edit boxes
        struct EditFrame { int x, y, w, h; } frames[] = {
            {36, 514, 386, 30},
            {580, 138, 104, 28}, {692, 138, 104, 28}, {804, 138, 104, 28}, {916, 138, 128, 28},
            {580, 194, 104, 28}, {692, 194, 104, 28}, {804, 194, 104, 28}, {916, 194, 128, 28},
            {580, 250, 104, 28}, {692, 250, 104, 28}, {804, 250, 104, 28},
            {580, 378, 284, 30}
        };
        for (const auto& f : frames) {
            fill_rounded_rect(g, S(f.x), S(f.y), S(f.w), S(f.h), S(6), tile_bg, Color(255, 45, 58, 78), 1.0f);
        }

        // Card 5: Live Activity Log (Right Bottom)
        fill_rounded_rect(g, S(564), S(442), S(496), S(242), S(10), card_bg, card_bd, 1.0f);
        draw_text_gdi(g, L"LIVE ACTIVITY LOG", f_sec, Color(255, 148, 163, 184), S(580), S(454), S(200), S(16));
        draw_text_gdi(g, L"OK  \u00B7  LOOT  \u00B7  WARN  \u00B7  ERR", f_badge, Color(255, 100, 116, 139),
                      S(820), S(454), S(224), S(16), StringAlignmentFar);
        // Subtle border around RichEdit
        fill_rounded_rect(g, S(578), S(476), S(468), S(194), S(6), Color(255, 10, 14, 20), tile_bd, 1.0f);
    }

    BitBlt(hdc, 0, 0, cw, ch, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);
}

HWND make_owner_btn(UiState& st, const wchar_t* text, int id, int x, int y, int w, int h) {
    HWND btn = CreateWindowExW(
        0, L"BUTTON", text,
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP,
        st.s(x), st.s(y), st.s(w), st.s(h),
        st.hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);
    SetWindowSubclass(btn, ButtonHoverSubclassProc, 1, reinterpret_cast<DWORD_PTR>(&st));
    return btn;
}

HWND make_dark_edit(UiState& st, int id, int x, int y, int w, int h, bool numeric = false) {
    DWORD style = WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_TABSTOP;
    if (numeric) style |= ES_NUMBER;
    // Inset cleanly inside the GDI+ rounded frame so text is vertically centered with zero ugly classic border
    HWND ed = CreateWindowExW(
        0, L"EDIT", L"", style,
        st.s(x + 7), st.s(y + (h - 18) / 2), st.s(w - 14), st.s(18),
        st.hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);
    SendMessageW(ed, WM_SETFONT, reinterpret_cast<WPARAM>(st.font_edit), TRUE);
    return ed;
}

HWND make_checkbox(UiState& st, const wchar_t* text, int id, int x, int y, int w, int h) {
    HWND chk = CreateWindowExW(
        0, L"BUTTON", text,
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP,
        st.s(x), st.s(y), st.s(w), st.s(h),
        st.hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);
    SetWindowSubclass(chk, ButtonHoverSubclassProc, 1, reinterpret_cast<DWORD_PTR>(&st));
    return chk;
}

void sync_button_states(UiState& st) {
    const BotTelemetry& t = st.last_telemetry;
    SetWindowTextW(st.btn_start_stop, t.running ? L"\u25A0  STOP AUTO-FARM (END)" : L"\u25B6  START AUTO-FARM");
    SetWindowTextW(st.btn_pause, t.paused ? L"\u25B6  RESUME" : L"\u23F8  PAUSE");
    EnableWindow(st.btn_pause, t.running ? TRUE : FALSE);
    EnableWindow(st.btn_test_loot, (!t.running && !t.sweeping_loot) ? TRUE : FALSE);
    SetWindowTextW(st.btn_pintop, st.always_on_top ? L"Pinned: ON" : L"Pin Top");

    InvalidateRect(st.btn_start_stop, nullptr, FALSE);
    InvalidateRect(st.btn_pause, nullptr, FALSE);
    InvalidateRect(st.btn_test_loot, nullptr, FALSE);
    InvalidateRect(st.btn_pintop, nullptr, FALSE);
}

LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    UiState* st = reinterpret_cast<UiState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (msg) {
        case WM_CREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            st = reinterpret_cast<UiState*>(cs->lpCreateParams);
            st->hwnd = hwnd;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));

            // Enable Windows 10/11 Dark Title Bar
            BOOL dark_mode = TRUE;
            DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMUTABLE_DARK_MODE */, &dark_mode, sizeof(dark_mode));

            // Create fonts & dark brushes
            st->font_ui = CreateFontW(-st->s(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                      DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                      CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
            st->font_ui_bold = CreateFontW(-st->s(13), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                           DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                           CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
            st->font_edit = CreateFontW(-st->s(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                        CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
            st->font_mono = CreateFontW(-st->s(12), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                        CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");

            st->brush_bg = CreateSolidBrush(RGB(11, 15, 23));
            st->brush_card = CreateSolidBrush(RGB(22, 27, 37));
            st->brush_input = CreateSolidBrush(RGB(14, 19, 28));

            st->icon_big = create_app_icon(32);
            st->icon_small = create_app_icon(16);
            SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(st->icon_big));
            SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(st->icon_small));

            // Header Buttons
            st->btn_reattach = make_owner_btn(*st, L"Re-Attach", ID_BTN_REATTACH, 742, 17, 100, 32);
            st->btn_reload = make_owner_btn(*st, L"Reload INI", ID_BTN_RELOAD, 850, 17, 98, 32);
            st->btn_pintop = make_owner_btn(*st, L"Pin Top", ID_BTN_PINTOP, 956, 17, 104, 32);

            // Command Deck Buttons (Card 1)
            st->btn_start_stop = make_owner_btn(*st, L"\u25B6  START AUTO-FARM", ID_BTN_START_STOP, 36, 116, 236, 44);
            st->btn_pause = make_owner_btn(*st, L"\u23F8  PAUSE", ID_BTN_PAUSE, 282, 116, 114, 44);
            st->btn_test_loot = make_owner_btn(*st, L"\u2726  TEST LOOT", ID_BTN_TEST_LOOT, 406, 116, 126, 44);

            // Trivia Solver Controls (Card 3)
            st->edit_trivia = make_dark_edit(*st, ID_EDIT_TRIVIA, 36, 514, 386, 30);
            SetWindowTextA(st->edit_trivia, "Quanto e (12 * 4) - 6?");
            st->btn_solve = make_owner_btn(*st, L"Solve", ID_BTN_SOLVE_TRIVIA, 432, 514, 100, 30);
            st->btn_copy_trivia = make_owner_btn(*st, L"Copy", ID_BTN_COPY_TRIVIA, 460, 569, 62, 30);

            // Quick Utility Strip (Card 3 bottom)
            st->btn_open_ini = make_owner_btn(*st, L"Open config.ini", ID_BTN_OPEN_INI, 36, 632, 158, 36);
            st->btn_moblist = make_owner_btn(*st, L"Load Moblist", ID_BTN_MOBLIST, 204, 632, 158, 36);
            st->btn_clear_log = make_owner_btn(*st, L"Clear Log", ID_BTN_CLEAR_LOG, 372, 632, 160, 36);

            // Loot Priority & Combat Tuning Form (Card 4)
            st->edit_key_loot = make_dark_edit(*st, ID_EDIT_KEY_LOOT, 580, 138, 104, 28);
            st->edit_key_target = make_dark_edit(*st, ID_EDIT_KEY_TARGET, 692, 138, 104, 28);
            st->edit_key_clear = make_dark_edit(*st, ID_EDIT_KEY_CLEAR, 804, 138, 104, 28);
            st->edit_attack_keys = make_dark_edit(*st, ID_EDIT_ATTACK_KEYS, 916, 138, 128, 28);

            st->edit_pre_loot = make_dark_edit(*st, ID_EDIT_PRE_LOOT, 580, 194, 104, 28, true);
            st->edit_loot_delay = make_dark_edit(*st, ID_EDIT_LOOT_DELAY, 692, 194, 104, 28, true);
            st->edit_loot_taps = make_dark_edit(*st, ID_EDIT_LOOT_TAPS, 804, 194, 104, 28, true);
            st->edit_post_loot = make_dark_edit(*st, ID_EDIT_POST_LOOT, 916, 194, 128, 28, true);

            st->edit_attack_delay = make_dark_edit(*st, ID_EDIT_ATTACK_DELAY, 580, 250, 104, 28, true);
            st->edit_macro_hits = make_dark_edit(*st, ID_EDIT_MACRO_HITS, 692, 250, 104, 28, true);
            st->edit_stuck_sec = make_dark_edit(*st, ID_EDIT_STUCK_SEC, 804, 250, 104, 28, true);

            st->combo_input_mode = CreateWindowExW(
                0, L"COMBOBOX", L"",
                WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_TABSTOP,
                st->s(916), st->s(250), st->s(128), st->s(140),
                hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_COMBO_INPUT_MODE)),
                GetModuleHandleW(nullptr), nullptr);
            SendMessageW(st->combo_input_mode, WM_SETFONT, reinterpret_cast<WPARAM>(st->font_edit), TRUE);
            SendMessageW(st->combo_input_mode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"postmessage"));
            SendMessageW(st->combo_input_mode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"sendmessage"));
            SendMessageW(st->combo_input_mode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"sendinput"));
            SetWindowTheme(st->combo_input_mode, L"DarkMode_CFD", nullptr);

            st->chk_clear_before_loot = make_checkbox(*st, L"Clear target (ESC) before loot", ID_CHK_CLEAR_BEFORE_LOOT, 580, 294, 224, 24);
            st->chk_loot_before_tab = make_checkbox(*st, L"Loot sweep before TAB target", ID_CHK_LOOT_BEFORE_TAB, 822, 294, 222, 24);
            st->chk_stop_on_death = make_checkbox(*st, L"Stop auto-farm on death", ID_CHK_STOP_ON_DEATH, 580, 322, 224, 24);
            st->chk_enable_beep = make_checkbox(*st, L"Audio alerts (milestone / death)", ID_CHK_ENABLE_BEEP, 822, 322, 222, 24);

            st->edit_window_title = make_dark_edit(*st, ID_EDIT_WINDOW_TITLE, 580, 378, 284, 30);
            st->btn_save_apply = make_owner_btn(*st, L"Save & Apply", ID_BTN_SAVE_APPLY, 876, 376, 168, 34);

            // Live Activity Log (RichEdit50W inside Card 5)
            LoadLibraryW(L"Msftedit.dll");
            st->rich_log = CreateWindowExW(
                0, MSFTEDIT_CLASS, L"",
                WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
                st->s(582), st->s(480), st->s(460), st->s(186),
                hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_RICH_LOG)),
                GetModuleHandleW(nullptr), nullptr);
            SendMessageW(st->rich_log, WM_SETFONT, reinterpret_cast<WPARAM>(st->font_mono), TRUE);
            SendMessageW(st->rich_log, EM_SETBKGNDCOLOR, 0, RGB(10, 14, 20));
            SetWindowTheme(st->rich_log, L"DarkMode_Explorer", nullptr);

            // Wire thread-safe log sink directly into RichEdit
            logger::set_sink([st](logger::Level level, const std::string& ts, const std::string& msg) {
                {
                    std::lock_guard<std::mutex> lk(st->log_mutex);
                    st->log_queue.push_back({level, ts, msg});
                }
                if (st->hwnd) {
                    PostMessageW(st->hwnd, WM_APP_LOG, 0, 0);
                }
            });

            populate_controls_from_config(*st, st->bot->config());

            // Pre-solve sample trivia for immediate visual clarity
            if (auto r = st->bot->solve_trivia("Quanto e (12 * 4) - 6?")) {
                st->trivia_expr = r->expression;
                st->trivia_answer = r->formatted_answer;
            }

            logger::success("PWI-BOT v3.0 Studio Dashboard initialized.");
            st->bot->attach();
            st->bot->print_active_settings();
            st->last_telemetry = st->bot->telemetry();
            sync_button_states(*st);

            SetTimer(hwnd, TIMER_TELEMETRY, 250, nullptr);
            return 0;
        }

        case WM_APP_LOG: {
            if (!st) return 0;
            std::deque<PendingLog> batch;
            {
                std::lock_guard<std::mutex> lk(st->log_mutex);
                batch.swap(st->log_queue);
            }
            for (const auto& entry : batch) {
                append_colored_log(st->rich_log, entry);
            }
            return 0;
        }

        case WM_TIMER: {
            if (st && wp == TIMER_TELEMETRY) {
                st->last_telemetry = st->bot->telemetry();
                sync_button_states(*st);
                // Redraw header status pill, command tiles, and telemetry card smoothly
                RECT r_hdr{0, 0, st->s(740), st->s(66)};
                RECT r_left{st->s(20), st->s(168), st->s(548), st->s(462)};
                InvalidateRect(hwnd, &r_hdr, FALSE);
                InvalidateRect(hwnd, &r_left, FALSE);
            }
            return 0;
        }

        case WM_COMMAND: {
            if (!st) return 0;
            const int id = LOWORD(wp);
            switch (id) {
                case ID_BTN_REATTACH:
                    st->bot->attach();
                    st->last_telemetry = st->bot->telemetry();
                    sync_button_states(*st);
                    InvalidateRect(hwnd, nullptr, FALSE);
                    break;

                case ID_BTN_RELOAD: {
                    BotConfig reloaded;
                    if (reloaded.load_from_file(st->config_path)) {
                        st->bot->update_config(reloaded);
                        populate_controls_from_config(*st, reloaded);
                        logger::success("Reloaded configuration from " + st->config_path + ".");
                        st->bot->print_active_settings();
                    } else {
                        logger::error("Failed to reload " + st->config_path + ".");
                    }
                    InvalidateRect(hwnd, nullptr, FALSE);
                    break;
                }

                case ID_BTN_PINTOP:
                    st->always_on_top = !st->always_on_top;
                    SetWindowPos(hwnd, st->always_on_top ? HWND_TOPMOST : HWND_NOTOPMOST,
                                 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
                    sync_button_states(*st);
                    logger::info(st->always_on_top ? "Window pinned Always On Top." : "Window unpinned.");
                    break;

                case ID_BTN_START_STOP:
                    if (st->bot->is_running()) {
                        st->bot->stop();
                    } else {
                        save_and_apply_from_ui(*st);
                        st->bot->start_auto_farm_async();
                    }
                    st->last_telemetry = st->bot->telemetry();
                    sync_button_states(*st);
                    break;

                case ID_BTN_PAUSE:
                    st->bot->toggle_pause();
                    st->last_telemetry = st->bot->telemetry();
                    sync_button_states(*st);
                    break;

                case ID_BTN_TEST_LOOT:
                    save_and_apply_from_ui(*st);
                    st->bot->start_loot_sweep_async();
                    st->last_telemetry = st->bot->telemetry();
                    sync_button_states(*st);
                    break;

                case ID_BTN_SOLVE_TRIVIA: {
                    const std::string q = get_edit_text(st->edit_trivia);
                    const auto res = st->bot->solve_trivia(q);
                    if (res.has_value()) {
                        st->trivia_expr = res->expression;
                        st->trivia_answer = res->formatted_answer;
                        logger::success("Trivia solved: " + res->expression + " = " + res->formatted_answer);
                    } else {
                        st->trivia_expr = "No valid expression found";
                        st->trivia_answer = "--";
                        logger::warn("Could not parse math expression from trivia input.");
                    }
                    RECT r_triv{st->s(30), st->s(550), st->s(540), st->s(618)};
                    InvalidateRect(hwnd, &r_triv, FALSE);
                    break;
                }

                case ID_BTN_COPY_TRIVIA:
                    if (st->trivia_answer != "--") {
                        copy_text_to_clipboard(hwnd, st->trivia_answer);
                        logger::success("Copied trivia answer '" + st->trivia_answer + "' to clipboard.");
                    }
                    break;

                case ID_BTN_OPEN_INI:
                    ShellExecuteA(hwnd, "open", st->config_path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                    break;

                case ID_BTN_MOBLIST:
                    st->bot->manage_moblist();
                    break;

                case ID_BTN_CLEAR_LOG:
                    SetWindowTextW(st->rich_log, L"");
                    break;

                case ID_BTN_SAVE_APPLY:
                    save_and_apply_from_ui(*st);
                    break;

                case ID_CHK_CLEAR_BEFORE_LOOT:
                    st->chk_clear_val = !st->chk_clear_val;
                    InvalidateRect(st->chk_clear_before_loot, nullptr, FALSE);
                    break;

                case ID_CHK_LOOT_BEFORE_TAB:
                    st->chk_before_tab_val = !st->chk_before_tab_val;
                    InvalidateRect(st->chk_loot_before_tab, nullptr, FALSE);
                    break;

                case ID_CHK_STOP_ON_DEATH:
                    st->chk_stop_death_val = !st->chk_stop_death_val;
                    InvalidateRect(st->chk_stop_on_death, nullptr, FALSE);
                    break;

                case ID_CHK_ENABLE_BEEP:
                    st->chk_beep_val = !st->chk_beep_val;
                    InvalidateRect(st->chk_enable_beep, nullptr, FALSE);
                    break;

                default:
                    break;
            }
            return 0;
        }

        case WM_DRAWITEM: {
            if (st) {
                draw_owner_button(*st, reinterpret_cast<const DRAWITEMSTRUCT*>(lp));
                return TRUE;
            }
            break;
        }

        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            if (st) {
                HDC hdc = reinterpret_cast<HDC>(wp);
                SetTextColor(hdc, RGB(241, 245, 249));
                SetBkColor(hdc, RGB(14, 19, 28));
                return reinterpret_cast<LRESULT>(st->brush_input);
            }
            break;
        }

        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN: {
            if (st) {
                HDC hdc = reinterpret_cast<HDC>(wp);
                SetTextColor(hdc, RGB(203, 213, 225));
                SetBkColor(hdc, RGB(22, 27, 37));
                return reinterpret_cast<LRESULT>(st->brush_card);
            }
            break;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            if (st) {
                RECT rc{};
                GetClientRect(hwnd, &rc);
                paint_dashboard(*st, hdc, rc);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_CLOSE:
            if (st && st->bot) {
                st->bot->stop();
                st->bot->wait_worker();
            }
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, TIMER_TELEMETRY);
            logger::set_sink(nullptr);
            if (st) {
                if (st->font_ui) DeleteObject(st->font_ui);
                if (st->font_ui_bold) DeleteObject(st->font_ui_bold);
                if (st->font_edit) DeleteObject(st->font_edit);
                if (st->font_mono) DeleteObject(st->font_mono);
                if (st->brush_bg) DeleteObject(st->brush_bg);
                if (st->brush_card) DeleteObject(st->brush_card);
                if (st->brush_input) DeleteObject(st->brush_input);
                if (st->icon_big) DestroyIcon(st->icon_big);
                if (st->icon_small) DestroyIcon(st->icon_small);
            }
            PostQuitMessage(0);
            return 0;

        default:
            break;
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool get_png_encoder_clsid(CLSID* out_clsid) {
    UINT num = 0, size = 0;
    GetImageEncodersSize(&num, &size);
    if (size == 0) return false;
    std::vector<BYTE> buf(size);
    auto* codecs = reinterpret_cast<ImageCodecInfo*>(buf.data());
    GetImageEncoders(num, size, codecs);
    for (UINT i = 0; i < num; ++i) {
        if (wcscmp(codecs[i].MimeType, L"image/png") == 0) {
            *out_clsid = codecs[i].Clsid;
            return true;
        }
    }
    return false;
}

bool capture_window_to_png(HWND hwnd, const std::string& out_path) {
    RECT rc{};
    if (!GetWindowRect(hwnd, &rc)) return false;
    const int w = rc.right - rc.left;
    const int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return false;

    HDC screenDC = GetDC(nullptr);
    HDC memDC = CreateCompatibleDC(screenDC);
    HBITMAP bmp = CreateCompatibleBitmap(screenDC, w, h);
    HGDIOBJ old = SelectObject(memDC, bmp);

    PrintWindow(hwnd, memDC, PW_RENDERFULLCONTENT);

    Bitmap gdip_bmp(bmp, nullptr);
    CLSID png_clsid{};
    bool ok = false;
    if (get_png_encoder_clsid(&png_clsid)) {
        const std::wstring wpath = to_wide(out_path);
        ok = (gdip_bmp.Save(wpath.c_str(), &png_clsid, nullptr) == Ok);
    }

    SelectObject(memDC, old);
    DeleteObject(bmp);
    DeleteDC(memDC);
    ReleaseDC(nullptr, screenDC);
    return ok;
}

} // namespace

int run_gui_app(PWIBot& bot, const std::string& config_path, const std::string& capture_png_path) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES};
    InitCommonControlsEx(&icc);

    GdiplusStartupInput gdi_in;
    ULONG_PTR gdi_token = 0;
    GdiplusStartup(&gdi_token, &gdi_in, nullptr);

    logger::set_console_enabled(false);

    UiState state;
    state.bot = &bot;
    state.config_path = config_path;

    // Detect primary DPI
    HDC screen_dc = GetDC(nullptr);
    const int dpi_x = screen_dc ? GetDeviceCaps(screen_dc, LOGPIXELSX) : 96;
    if (screen_dc) ReleaseDC(nullptr, screen_dc);
    state.dpi_scale = static_cast<float>(dpi_x) / 96.0f;

    const wchar_t* cls_name = L"PWIBotStudioWindowClass";
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = MainWndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.lpszClassName = cls_name;
    RegisterClassExW(&wc);

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT wr{0, 0, state.s(1080), state.s(700)};
    AdjustWindowRectEx(&wr, style, FALSE, 0);

    const int win_w = wr.right - wr.left;
    const int win_h = wr.bottom - wr.top;
    const int screen_w = GetSystemMetrics(SM_CXSCREEN);
    const int screen_h = GetSystemMetrics(SM_CYSCREEN);
    const int pos_x = (std::max)(0, (screen_w - win_w) / 2);
    const int pos_y = (std::max)(0, (screen_h - win_h) / 2);

    HWND hwnd = CreateWindowExW(
        0, cls_name, L"PWI-BOT  \u2014  Consolidated Studio Dashboard",
        style, pos_x, pos_y, win_w, win_h,
        nullptr, nullptr, wc.hInstance, &state);

    if (!hwnd) {
        GdiplusShutdown(gdi_token);
        return 1;
    }

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    if (!capture_png_path.empty()) {
        // Pump pending log/paint messages briefly, capture screenshot, then close cleanly
        const DWORD deadline = GetTickCount() + 350;
        MSG pmsg{};
        while (GetTickCount() < deadline) {
            while (PeekMessageW(&pmsg, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&pmsg);
                DispatchMessageW(&pmsg);
            }
            Sleep(15);
        }
        UpdateWindow(hwnd);
        const bool ok = capture_window_to_png(hwnd, capture_png_path);
        DestroyWindow(hwnd);
        GdiplusShutdown(gdi_token);
        return ok ? 0 : 2;
    }

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    GdiplusShutdown(gdi_token);
    return static_cast<int>(msg.wParam);
}
