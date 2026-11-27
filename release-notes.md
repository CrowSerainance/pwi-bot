# Release Notes — pwi-bot (v2.2.0-consolidated)

- **Loot Priority Overhaul**:
  - Clears active/lingering mob targets (`ESC` / `key_clear_target`) before looting so nearby mobs don't hijack the character away from drops.
  - Added dedicated `[loot]` timing controls (`pre_loot_delay_ms`, `loot_delay_ms`, `post_loot_delay_ms`, `loot_iterations`, `loot_before_first_target`) so drops land and pickup animations complete before pressing `TAB`.
  - Added Menu **Option 7: Test Loot Priority Sweep** for one-click in-game verification.
- **Control & Input Polish**:
  - Added interruptible `smart_sleep()` with instant tap **Pause/Resume (`F9`)** and instant **Stop (`END`)**.
  - Added configurable `input_mode` (`postmessage`, `sendmessage`, `sendinput`) with proper extended-key scan codes.
  - Added multi-skill rotation (`attack_keys = F1, F2, ...`), friendly key names in `config.ini`, optional periodic Macro Mode heal/mana/buff cycles, and Menu **Option 6: Reload `config.ini`**.
