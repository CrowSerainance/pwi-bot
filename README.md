# pwi-bot v3.0 (Consolidated Studio Desktop App)

Single consolidated 64-bit Windows `.exe` merging **`pwbot2_64-main`** and **`PwK-main`** into one folder (`src/`) and one native dark-mode desktop executable (`pwi-bot.exe`).

## Highlights
- **Native Dark-Mode Studio UI**: Double-click `pwi-bot.exe` to launch the GDI+ obsidian/gold dashboard (no console window flash, Always-On-Top pin toggle, live HP/MP gradient bars, color-coded activity log, and one-click `Save & Apply` to `config.ini`).
- **Loot Priority Engine**: Clears lingering mob targets (`ESC`) before looting, waits for drops (`pre_loot_delay_ms`), taps Pickup patiently (`loot_delay_ms`), and includes a one-click **Test Loot** button to verify drops in-game.
- **Dual Mode (Full Memory + Macro Fallback)**: Auto-detects 32-bit vs 64-bit Perfect World clients and multi-level pointer chains; falls back smoothly to Window-Only (Macro) Mode with multi-skill rotation (`F1, F2, ...`), instant tap Pause (`F9`), and instant Stop (`END`).
- **Built-in Anti-Bot Trivia Solver**: Evaluates math trivia via `tinyexpr` (`PwK-main`) with one-click **Copy** to clipboard.
- **CLI Mode Preserved**: Supports `--cli` (classic terminal menu), `--self-test`, `--trivia "<expr>"`, and `--config <path>`.

## Quick Start
1. Double-click `pwi-bot.exe` (run as Administrator for Full Memory Mode).
2. Confirm your **Loot Key** (default `F8`) and click **Test Loot** next to drops. *(If PWI ignores background `F8`, switch `Input Mode` to `sendinput` and click **Save & Apply**.)*
3. Click **Start Auto-Farm** (`F9` to pause/resume, `END` to stop immediately).

## Rebuild from Source
Run `src\build.bat` (Visual Studio 2022 C++ Build Tools).
