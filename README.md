# Renzo-AutoWheel

SKSE radial menu for Skyrim SE/AE **1.7.104** that finds every power, lesser power, shout (and optionally spell) the player has, from any mod, and casts it the moment you pick it.

Status: **0.1.0 milestone build, not yet tested in game.**

## What works in this build
- Detection of powers / lesser powers / shouts / spells from the player's added spells, base actor list and race, rescanned on load, new game and every time the wheel opens (so things learned mid-game appear without a restart).
- Smart sort: vanilla masters first, then by source plugin, then type, then name. Stable colour per source plugin.
- Native ring (1–20 slots per page, paging with mouse wheel or LB/RB), drawn through SKSE Menu Framework's HUD layer with an ease-out open animation and a centre panel (name, type, source plugin).
- Input: **V** hold-and-release to cast, or tap V for a sticky wheel (left click casts, right click/Esc closes); **hold Back** on a gamepad with the right stick to pick, release to cast; a short Back tap still opens the Wait menu. Both keys rebindable in `settings.json`.
- Casting with no keypress injection: lesser powers and fire-and-forget spells cast through the player's instant caster with magicka cost; shouts cast the highest unlocked word and apply the voice cooldown scaled by `ShoutRecoveryMult`; concentration spells equip; greater powers equip to the voice slot until the engine recharge read is verified.
- Never casts while the game is paused or a game menu is open (Skyrim Souls RE safe).
- Global settings in `Documents/My Games/Skyrim Special Edition/SKSE/Renzo-AutoWheel/settings.json`.

## Planned (next milestones)
Magelight UI settings page, Magic menu display filter, per-save co-save data, HUD widget, greater-power recharge, in-game verification.

## Requirements
SKSE 2.3.x for 1.7.104, Address Library for SKSE Plugins (1.7.104), SKSE Menu Framework 3.x. Magelight UI 1.1+ (settings page, next milestone).

## Build (Linux host)
clang-cl + lld-link + an `xwin` MSVC sysroot + prebuilt vcpkg deps (`x64-windows-clangcl`), see `build.sh`. Then:

```
python3 tools/iddb_check.py build/Renzo-AutoWheel.dll versionlib-1-7-104-0.bin <CommonLibSSE-NG>
```

The check verifies the Address Library flag and that every AE ID reachable from the CommonLib functions listed in `tools/used_functions.txt` exists in the 1.7.104 Address Library.

## License
MIT, see `LICENSE`, `THIRD_PARTY_NOTICES.md` and `CREDITS.md`.
