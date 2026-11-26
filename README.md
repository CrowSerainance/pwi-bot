# pwi-bot (Consolidated Program)

Single consolidated 64-bit Windows bot merging **`pwbot2_64-main`** and **`PwK-main`** into one folder (`src/`) and one executable (`pwi-bot.exe`).

## Consolidated Features
- **External 64-bit Client Engine (`pwbot2_64-main`)**: Window title, `ElementClient Window` class, and `elementclient_64.exe` / `ElementClient.exe` process discovery; safe memory reading for HP/MP/Level/Money/Exp/Target/XYZ; TAB/F1/F8 auto-farming; `moblist.dat` persistence.
- **Safety, Unstuck & Trivia (`PwK-main`)**: Timestamped color console logging, `Vector3` math, 60-second combat stuck recovery (`W`/`D`/`A`), death detection & audio alerts, 50-kill milestones, `tinyexpr` anti-bot math trivia solver, and preserved low-level memory patch/hook helpers (`src/pwk_internal.hpp`).
- **Unified Configuration**: All offsets, hotkeys, delays, and thresholds live in `config.ini` (no recompiling required to change server offsets).

## Quick Start
1. Edit `config.ini` to match your Perfect World server window title and offsets.
2. Run `pwi-bot.exe` as Administrator.
3. Optional CLI checks:
   - `pwi-bot.exe --self-test`
   - `pwi-bot.exe --trivia "Quanto e 15 + 27?"`

## Rebuild from Source
Run `src\build.bat` (requires Visual Studio 2022 C++ Build Tools).
