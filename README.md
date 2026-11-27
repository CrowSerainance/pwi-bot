# pwi-bot (Consolidated Program)

Single consolidated 64-bit Windows bot merging **`pwbot2_64-main`** and **`PwK-main`** into one folder (`src/`) and one executable (`pwi-bot.exe`).

## Consolidated Features
- **Loot Priority Phase**: Clears lingering mob targets (`ESC`) before looting, waits for drops to land (`pre_loot_delay_ms`), taps the Pickup key patiently (`loot_delay_ms`) so the character finishes walking to each drop instead of immediately chasing the next mob, and includes **Option 7 (Test Loot Priority Sweep)** to verify your pickup key in-game.
- **Dual Mode (Full Memory + Macro Fallback)**: Auto-detects 32-bit vs 64-bit Perfect World clients and multi-level pointer chains; seamlessly falls back to **Window-Only (Macro) Mode** with multi-skill rotation (`attack_keys`), periodic heal/mana/buff cycles, and instant tap Pause (`F9`) / Stop (`END`).
- **Flexible Input Engine**: Supports `postmessage` (background), `sendmessage`, and `sendinput` (hardware scan-codes when focused — useful if a server ignores background `F8` pickup messages).
- **Safety, Unstuck & Trivia (`PwK-main`)**: Timestamped color console logging, `Vector3` math, 60-second combat stuck recovery (`W`/`D`/`A`), death detection & audio alerts, kill milestones, `tinyexpr` anti-bot math trivia solver, and preserved low-level memory patch/hook helpers (`src/pwk_internal.hpp`).
- **Hot-Reloadable Config**: Edit `config.ini` (with friendly key names like `TAB`, `F1`, `F8`, `ESC`, `F9`, `END`) and press **Option 6** to reload without restarting.

## Quick Start
1. Bind Perfect World's **Pick Up** action to `F8` (or update `key_loot` in `config.ini`).
2. Run `pwi-bot.exe` as Administrator.
3. Run **Option 7** to confirm your character picks up nearby drops. (If PWI ignores background `F8`, set `input_mode = sendinput` in `config.ini` and press **Option 6** to reload.)
4. Press **Option 1** to start Auto-Farm (`F9` to pause/resume, `END` to stop immediately).

## CLI Verification & Rebuild
- Self-test: `pwi-bot.exe --self-test`
- Trivia test: `pwi-bot.exe --trivia "Quanto e 15 + 27?"`
- Rebuild from source: run `src\build.bat` (Visual Studio 2022 C++ Build Tools).
