#include <cmath>
#include <cstdio>
#include <iostream>
#include <string>

#include "bot.hpp"
#include "config.hpp"
#include "logger.hpp"
#include "pwk_internal.hpp"
#include "trivia.hpp"
#include "vector.hpp"

namespace {

int run_self_test(const std::string& config_path) {
    logger::info("Running pwi-bot consolidated self-test...");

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

    logger::success("All consolidated pwi-bot self-tests PASSED.");
    return 0;
}

void print_banner() {
    std::cout << "=========================================================\n"
              << "  PWI-BOT v2.2 (Consolidated: pwbot2_64-main + PwK-main) \n"
              << "=========================================================\n";
}

} // namespace

int main(int argc, char* argv[]) {
    std::string config_path = "config.ini";

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--config" && i + 1 < argc) {
            config_path = argv[++i];
        } else if (arg == "--self-test") {
            return run_self_test(config_path);
        } else if (arg == "--trivia" && i + 1 < argc) {
            TriviaSolver solver;
            const auto res = solver.solve_message(argv[++i], false);
            if (res.has_value()) {
                std::cout << res->expression << " = " << res->formatted_answer << "\n";
                return 0;
            }
            std::cerr << "Unable to evaluate trivia expression.\n";
            return 1;
        } else if (arg == "--help" || arg == "-h") {
            std::cout << "Usage: pwi-bot.exe [--config <path>] [--self-test] [--trivia \"<expr>\"]\n";
            return 0;
        }
    }

    print_banner();

    BotConfig config;
    if (!config.load_from_file(config_path)) {
        logger::warn("Config file '" + config_path + "' not found; creating default config.");
        config.save_default(config_path);
    } else {
        logger::success("Loaded configuration from " + config_path);
    }

    PWIBot bot(config);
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
            case 1:
                bot.run_auto_farm();
                break;
            case 2:
                bot.monitor_character_stats();
                break;
            case 3:
                bot.manage_moblist();
                break;
            case 4:
                bot.run_trivia_console();
                break;
            case 5:
                bot.attach();
                break;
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
            case 7:
                bot.run_loot_sweep_test();
                break;
            case 0:
                logger::info("Exiting pwi-bot.");
                break;
            default:
                logger::warn("Invalid option.");
                break;
        }
    }

    return 0;
}
