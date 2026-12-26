# AutoWheel

SKSE radial menu for Skyrim SE/AE **1.7.104** that finds every power, lesser power, shout (and optionally spell) the player has, from any mod, and casts it the moment you pick it.

Status: **0.2.6** (renamed from Renzo-AutoWheel; settings and layouts move automatically from `SKSE/Renzo-AutoWheel/` to `SKSE/AutoWheel/` on first launch)

## What works in this build
- Detection of powers / lesser powers / shouts / spells from the player's added spells, base actor list and race, rescanned on load, new game and every time the wheel opens (so things learned mid-game appear without a restart).
- Smart sort: vanilla masters first, then by source plugin, then type, then name. Stable colour per source plugin.
- Native ring (1–20 slots per page, paging with mouse wheel or LB/RB), drawn through SKSE Menu Framework's HUD layer with an ease-out open animation and a centre panel (name, type, source plugin).
- Input: **V** hold-and-release to cast, or tap V for a sticky wheel (left click casts, right click/Esc closes); **hold Back** on a gamepad with the right stick to pick, release to cast; a short Back tap still opens the Wait menu. Both keys rebindable in `settings.json`.
- Casting with no keypress injection: lesser powers and fire-and-forget spells cast through the player's instant caster with magicka cost; shouts cast the highest unlocked word and apply the voice cooldown scaled by `ShoutRecoveryMult`; concentration spells equip; greater powers equip to the voice slot by default; with `autoCastGreaterPowers` on they cast directly and use the engine's own once-a-day list (`Actor::IsInCastPowerList` / `AddCastPower`), so the normal 24-hour recharge applies.
- Never casts while the game is paused or a game menu is open (Skyrim Souls RE safe).
- Global settings in `Documents/My Games/Skyrim Special Edition/SKSE/AutoWheel/settings.json`.

- **Settings page (Magelight UI)**: tabs Wheel (live ring preview), Entries (pin / reorder / hide each detected entry, search), HUD, Casting, Input (key capture for the keyboard key, gamepad button, hold and tap times) and Saves. Opened with the **Open options menu** bind (keyboard and/or gamepad, unbound by default). Set it on the **AutoWheel > Settings** page in SKSE Menu Framework (Set key, then close the menu and press the key), in the options menu itself, or as `optionsKey` / `optionsGamepadKey` in `settings.json`. Writes `settings.json` and the layout.
- **HUD widget**: current shout/power with cooldown sweep and seconds left; position, scale, opacity, fade time configurable.
- **Layouts**: pins and hidden entries stored either globally (`layout.json`) or per save in the SKSE co-save (`RAWL`/`LAYT`), chosen with `layoutScope`. Form references are stored as plugin name + local ID so load-order changes are safe.

- **Cast safety (0.2.1)**: one AutoWheel cast at a time with a configurable gap (default 400 ms) and at most one queued cast; casts are refused (with a notification and a log line) during killmoves/paired animations, ragdoll or knockdown, stagger, an ongoing shout, and by default while jumping/falling, mounted, sitting/in furniture, or mid attack/cast animation (swimming optional). Shouts go through the game's own shout animation path (equip to voice, `shoutStart`, hold for the word, `shoutRelease`) and the previous power/shout is put back afterwards; `animatedShouts: false` restores the 0.2.0 direct cast. Every cast, block, queue and drop is logged.

- **Favorites (0.2.2, off by default)**: `includeFavorites` adds what you favorited in the vanilla Favorites menu as a gold "Favorite" group (first by default): spells/powers/shouts (`favoritesMagic`) and weapons, armour, potions, food, poisons, ingredients, scrolls, ammo and torches (`favoritesItems`). Duplicates of detected entries are skipped (`favoritesDedupe`). Picking an item equips it (one-handed weapons, scrolls and favorited spells to `favoritesHand`: right, left, or both for spells) or uses it (potions, food, poisons, ingredients). Equips go through the same lock/debounce, with only the killmove/ragdoll checks; favorited powers and shouts use the normal safe cast path. They count toward the slot limit and overflow onto further pages. Toggle in the options page or on the AutoWheel SMF page.

- **Hide in menus (0.2.4, on by default)**: `hideInFavorites` hides everything on the wheel (including favorited items) from the Favorites menu; `hideInMagic` hides wheel spells, powers and shouts from the Magic menu. Display only: AutoWheel adds a SkyUI list data processor that sets `filterFlag = 0` on those entries, so SkyUI's own category filter leaves them out. Nothing is unfavorited or removed from the save; the engine rebuilds the lists on every menu open, so turning it off or taking an entry off the wheel restores it on the next open. Needs SkyUI-style menus (SkyUI, Dragonborn UI and other SkyUI reskins); with other menus nothing is hidden (logged).
- **MISC favorites (0.2.4)**: favorited misc items (e.g. Campfire tents, cooking pots, kits) appear in the Favorites group; picking one "uses" it the way the inventory does (equip request, which fires the item's own script such as Campfire's placement), never drops it.

## Planned (next milestones)
In-game verification.

## Requirements
Required:
- SKSE64 2.3.1+ (for Skyrim 1.7.104)
- Address Library for SKSE Plugins (all-in-one AE)
- SKSE Menu Framework 3.0+

Optional:
- Magelight UI 1.1+ with host 0.30.1+ (only the full options page needs it)
- SkyUI 5.2+ or a SkyUI-based menu skin (hide wheel entries in the Favorites/Magic menus)
- Campfire (place favorited tents and kits from the wheel; not a master)

## Files
- `SKSE/Plugins/AutoWheel.dll`
- `Magelight/AutoWheel/settings/` (index.html, app.js, style.css)

## Build (Linux host)
clang-cl + lld-link + an `xwin` MSVC sysroot + vcpkg deps (`x64-windows-clangcl`, packages listed in `vcpkg.json`), see `build.sh` (set `COMMONLIB_PATH`, `XWIN_SYSROOT`, `VCPKG_INSTALLED_DIR`, optionally `BUILD_DIR`). On Windows, configure the same `CMakeLists.txt` with MSVC or clang-cl and `-DCOMMONLIB_PATH=external/CommonLibSSE-NG`. Then:

```
python3 tools/iddb_check.py build/AutoWheel.dll versionlib-1-7-104-0.bin <CommonLibSSE-NG>
```

The check verifies the Address Library flag and that every AE ID reachable from the CommonLib functions listed in `tools/used_functions.txt` exists in the 1.7.104 Address Library.

## License
Copyright (C) 2026 Renzo. GPL-3.0-or-later (AutoWheel is built on CommonLibSSE-NG, GPL-3.0): see `LICENSE` (unmodified GNU GPL v3 text), `COPYRIGHT.md`, `THIRD_PARTY_NOTICES.md` and `CREDITS.md`. Up to 0.2.4's first Nexus upload the project was labelled MIT; from now on the whole project is GPL-3.0-or-later. The only MIT code is the third-party Magelight UI API headers in `thirdparty/` (license in `thirdparty/MagelightUI-LICENSE.txt`).

## Complete source
The Nexus main download contains the complete corresponding source in `Source/` (with `LICENSE.txt` and `README.txt` at the archive root), and the same tree is the optional file `AutoWheel-<version>-source.zip`. Both include the exact CommonLibSSE-NG 16.7.0 source the DLL was built against as `external/CommonLibSSE-NG`; `build.sh` uses it automatically.
