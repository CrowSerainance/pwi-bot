# Release Notes — pwi-bot (v2.0.0-consolidated)

- **Consolidated Sources**: Merged `pwbot2_64-main` (64-bit external bot) and `PwK-main` (auto-farming safety, stuck recovery, color logging, `Vector3`, `tinyexpr` auto-trivia solver) into one program (`pwi-bot.exe`) with a single `src/` folder.
- **Improvements**:
  - Runtime-editable `config.ini` for server offsets, window title/class/process fallback, hotkeys, and delays.
  - Background-friendly `PostMessage` key input with scan codes and configurable fallback.
  - Safe zero-division guards on HP/MP percentages, fixed timestamp formatting, and leak-free `tinyexpr` trivia parsing.
  - Built-in `--self-test` and `--trivia` CLI verification modes.
