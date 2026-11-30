#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cmath>
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#include <iostream>
#include <shellapi.h>
#include <string>
#include <vector>

#include "bot.hpp"
#include "config.hpp"
#include "logger.hpp"
#include "pwk_internal.hpp"
#include "trivia.hpp"
#include "ui.hpp"
#include "vector.hpp"

namespace {

void ensure_cli_console(bool allocate_if_missing) {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    const DWORD out_type = (hOut && hOut != INVALID_HANDLE_VALUE) ? GetFileType(hOut) : FILE_TYPE_UNKNOWN;

    if (out_type == FILE_TYPE_DISK || out_type == FILE_TYPE_PIPE) {
        int fd_out = _open_osfhandle(reinterpret_cast<intptr_t>(hOut), _O_TEXT);
        if (fd_out != -1) {
            _dup2(fd_out, _fileno(stdout));
            setvbuf(stdout, nullptr, _IONBF, 0);
            std::cout.clear();
        }
        HANDLE hErr = GetStdHandle(STD_ERROR_HANDLE);
        if (hErr && hErr != INVALID_HANDLE_VALUE) {
            int fd_err = _open_osfhandle(reinterpret_cast<intptr_t>(hErr), _O_TEXT);
            if (fd_err != -1) {
                _dup2(fd_err, _fileno(stderr));
                setvbuf(stderr, nullptr, _IONBF, 0);
                std::cerr.clear();
            }
        }
        return;
    }

    if (AttachConsole(ATTACH_PARENT_PROCESS) || (allocate_if_missing && AllocConsole())) {
        FILE* fp = nullptr;
        freopen_s(&fp, "CONOUT$", "w", stdout);
        freopen_s(&fp, "CONOUT$", "w", stderr);
        freopen_s(&fp, "CONIN$", "r", stdin);
        std::cout.clear();
        std::cerr.clear();
        std::cin.clear();
    }
}

int run_self_test(const std::string& config_path) {
    logger::set_console_enabled(true);
    logger::info("Running pwi-bot v3.0 consolidated self-test...");

    // 1. Config load + loot priority + friendly VK parsing test
    BotConfig cfg;
    if (!cfg.load_from_file(config_path) || cfg.offsets.pointer_chain.empty() || cfg.attack_keys.empty()) {
        logger::error("Self-test failed: could not load " + config_path);
        return 1;
    }
    if (BotConfig::parse_vk("F8", 0) != 0x77 || BotConfig::parse_vk("ESC", 0) != 0x1B ||
        BotConfig::vk_name(0x77) != "F8" || BotConfig::vk_name(0x09) != "TAB") {
        logger::error("Self-test failed: VK parser/formatter mismatch.");
        return 1;
    }
    if (!cfg.clear_target_before_loot || cfg.pre_loot_delay_ms <= 0 || cfg.loot_delay_ms <= 0) {
        logger::error("Self-test failed: loot priority defaults invalid.");
        return 1;
    }
    logger::success("Config loaded (" + config_path + ") | Loot=" + BotConfig::vk_name(cfg.key_loot) +
                    " (clear=" + BotConfig::vk_name(cfg.key_clear_target) +
                    ", pre=" + std::to_string(cfg.pre_loot_delay_ms) + "ms, tap=" +
                    std::to_string(cfg.loot_delay_ms) + "ms, mode=" + cfg.input_mode + ")");

    // 2. Vector3 math test (PwK-main)
    const Vector3 a(0.0f, 0.0f, 0.0f);
    const Vector3 b(3.0f, 4.0f, 0.0f);
    if (std::fabs(a.distance(b) - 5.0f) > 1e-4f) {
        logger::error("Self-test failed: Vector3 distance mismatch.");
        return 1;
    }
    logger::success("Vector3 math verified (distance = 5.00).");

    // 3. Trivia solver test (PwK-main tinyexpr)
    TriviaSolver solver(cfg.trivia_trigger);
    const auto r1 = solver.solve_message("Quanto e 15 + 27?", true);
    const auto r2 = solver.solve_message("What is (12 * 3) - 6?", false);
    if (!r1.has_value() || r1->formatted_answer != "42" ||
        !r2.has_value() || r2->formatted_answer != "30") {
        logger::error("Self-test failed: TriviaSolver returned unexpected result.");
        return 1;
    }
    logger::success("TriviaSolver verified ('Quanto e 15 + 27?' -> 42, '(12 * 3) - 6' -> 30).");

    // 4. Safe CharacterStats percentage test (pwbot2_64 divide-by-zero fix)
    CharacterStats empty_stats{};
    if (empty_stats.hp_percent() != 0 || empty_stats.mp_percent() != 0) {
        logger::error("Self-test failed: CharacterStats zero-guard check failed.");
        return 1;
    }
    logger::success("CharacterStats zero-guard verified.");

    logger::success("All consolidated pwi-bot v3.0 self-tests PASSED.");
    return 0;
}

int run_cli_menu(PWIBot& bot, const std::string& config_path) {
    logger::set_console_enabled(true);
    std::cout << "=========================================================\n"
              << "  PWI-BOT v3.0 CLI (Consolidated: pwbot2_64 + PwK-main)  \n"
              << "=========================================================\n";

    bot.attach();
    bot.print_active_settings();

    int choice = -1;
    while (choice != 0) {
        const char* mode_label = bot.has_memory()
                                     ? "Full Memory Mode"
                                     : (bot.has_window() ? "Window-Only (Macro) Mode" : "Not Attached");
        std::cout << "\n--- Main Menu [" << mode_label << "] ---\n"
                  << "1. Start Consolidated Auto-Farm (Loot Priority + Rotation + Pause/Stop)\n"
                  << "2. Live Character Stats Monitor\n"
                  << "3. Moblist Manager (load/record moblist.dat)\n"
                  << "4. Anti-Bot Math Trivia Solver (tinyexpr)\n"
                  << "5. Re-attach to Perfect World Client\n"
                  << "6. Reload config.ini & Show Active Settings\n"
                  << "7. Test Loot Priority Sweep (verify pickup key in-game)\n"
                  << "0. Exit\n"
                  << "Select option: ";

        if (!(std::cin >> choice)) {
            std::cin.clear();
            std::cin.ignore(1024, '\n');
            continue;
        }

        switch (choice) {
            case 1: bot.run_auto_farm(); break;
            case 2: bot.monitor_character_stats(); break;
            case 3: bot.manage_moblist(); break;
            case 4: bot.run_trivia_console(); break;
            case 5: bot.attach(); break;
            case 6: {
                BotConfig reloaded;
                if (reloaded.load_from_file(config_path)) {
                    bot.update_config(reloaded);
                    logger::success("Reloaded " + config_path);
                    bot.print_active_settings();
                } else {
                    logger::error("Failed to reload " + config_path);
                }
                break;
            }
            case 7: bot.run_loot_sweep_test(); break;
            case 0: logger::info("Exiting pwi-bot."); break;
            default: logger::warn("Invalid option."); break;
        }
    }
    return 0;
}

std::vector<std::string> get_args_utf8() {
    std::vector<std::string> args;
    int argc = 0;
    LPWSTR* argv_w = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv_w) return args;
    for (int i = 0; i < argc; ++i) {
        const int needed = WideCharToMultiByte(CP_UTF8, 0, argv_w[i], -1, nullptr, 0, nullptr, nullptr);
        if (needed > 1) {
            std::string s(static_cast<size_t>(needed - 1), '\0');
            WideCharToMultiByte(CP_UTF8, 0, argv_w[i], -1, &s[0], needed, nullptr, nullptr);
            args.push_back(std::move(s));
        } else {
            args.emplace_back();
        }
    }
    LocalFree(argv_w);
    return args;
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    const std::vector<std::string> args = get_args_utf8();
    std::string config_path = "config.ini";
    std::string capture_path;
    bool cli_mode = false;

    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& arg = args[i];
        if (arg == "--config" && i + 1 < args.size()) {
            config_path = args[++i];
        } else if (arg == "--capture" && i + 1 < args.size()) {
            capture_path = args[++i];
        } else if (arg == "--cli") {
            cli_mode = true;
        } else if (arg == "--self-test") {
            ensure_cli_console(false);
            return run_self_test(config_path);
        } else if (arg == "--trivia" && i + 1 < args.size()) {
            ensure_cli_console(false);
            TriviaSolver solver;
            const auto res = solver.solve_message(args[++i], false);
            if (res.has_value()) {
                std::fprintf(stdout, "%s = %s\n", res->expression.c_str(), res->formatted_answer.c_str());
                return 0;
            }
            std::fprintf(stderr, "Unable to evaluate trivia expression.\n");
            return 1;
        } else if (arg == "--help" || arg == "-h") {
            ensure_cli_console(false);
            std::fprintf(stdout, "Usage: pwi-bot.exe [--config <path>] [--cli] [--self-test] [--trivia \"<expr>\"]\n");
            return 0;
        }
    }

    BotConfig config;
    if (!config.load_from_file(config_path)) {
        config.save_to_file(config_path);
    }

    PWIBot bot(config);
    if (cli_mode) {
        ensure_cli_console(true);
        return run_cli_menu(bot, config_path);
    }

    return run_gui_app(bot, config_path, capture_path);
}
