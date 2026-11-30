# Release Notes — pwi-bot (v3.0.0-consolidated)

- **Native Win32/GDI+ Dark Studio GUI (`pwi-bot.exe`)**:
  - Upgraded to a zero-dependency native Windows desktop `.exe` (`/SUBSYSTEM:WINDOWS`, high-DPI aware, Windows 10/11 dark title bar, custom GDI+ vector emblem icon).
  - **Command Deck**: One-click **Start / Stop Auto-Farm**, **Pause / Resume (`F9`)**, **Test Loot Sweep**, and live session tiles (`Status`, `Kills/Cycles`, `Uptime`, `Input Mode`).
  - **Character Telemetry**: Smooth GDI+ gradient HP/MP bars and live Level / Target ID / Gold / XYZ cards (with clean Macro Mode fallback indicator).
  - **Live-Editable Loot & Combat Panel**: Edit hotkeys, skill rotation (`F1, F2, ...`), `[loot]` delays & taps, `input_mode` (`postmessage` / `sendmessage` / `sendinput`), and safety toggles directly in the UI with **Save & Apply** to `config.ini`.
  - **Built-in Math Trivia Solver & Color Activity Log**: Instant `tinyexpr` evaluation with one-click clipboard copy, plus color-coded timestamped `RichEdit` logs.
  - **Full CLI Backward Compatibility**: `--self-test`, `--trivia "<expr>"`, `--cli`, and `--config <path>` remain fully supported.
