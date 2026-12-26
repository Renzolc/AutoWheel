// AutoWheel - radial quick-cast wheel for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "Settings.h"

namespace AW
{
    Settings& Settings::Get()
    {
        static Settings s;
        return s;
    }

    std::filesystem::path Settings::Dir()
    {
        auto dir = SKSE::log::log_directory();  // My Games/Skyrim Special Edition/SKSE
        std::filesystem::path p = dir ? *dir : std::filesystem::path("Data/SKSE/Plugins");
        const auto cur = p / "AutoWheel";
        // 0.2.5: the mod was renamed from Renzo-AutoWheel. Move the old settings folder
        // (settings.json, layout.json, per-save layouts) once, so existing setups carry over.
        static const bool migrated = [&] {
            const auto old = p / "Renzo-AutoWheel";
            std::error_code ec;
            if (!std::filesystem::exists(cur, ec) && std::filesystem::is_directory(old, ec)) {
                std::filesystem::rename(old, cur, ec);
                if (ec) {
                    ec.clear();
                    std::filesystem::copy(old, cur, std::filesystem::copy_options::recursive, ec);
                }
            }
            return true;
        }();
        (void)migrated;
        return cur;
    }

    nlohmann::json Settings::ToJson() const
    {
        return {
            { "slots", slots }, { "radius", radius }, { "thickness", thickness }, { "openAnimMs", openAnimMs },
            { "colorByMod", colorByMod }, { "mouseSensitivity", mouseSensitivity }, { "invertMouseY", invertMouseY },
            { "includeShouts", includeShouts }, { "includeGreaterPowers", includeGreaterPowers },
            { "includeLesserPowers", includeLesserPowers }, { "includeSpells", includeSpells },
            { "equipOnlyVoice", equipOnlyVoice }, { "autoCastGreaterPowers", autoCastGreaterPowers },
            { "includeFavorites", includeFavorites }, { "favoritesMagic", favoritesMagic }, { "favoritesItems", favoritesItems },
            { "favoritesDedupe", favoritesDedupe }, { "favoritesFirst", favoritesFirst }, { "favoritesHand", favoritesHand },
            { "openKey", openKey }, { "gamepadKey", gamepadKey }, { "gamepadHoldMs", gamepadHoldMs }, { "tapMs", tapMs },
            { "optionsKey", optionsKey }, { "optionsGamepadKey", optionsGamepadKey },
            { "castDebounceMs", castDebounceMs }, { "blockMidair", blockMidair }, { "blockSwimming", blockSwimming },
            { "blockMounted", blockMounted }, { "blockSitting", blockSitting }, { "blockAttacking", blockAttacking },
            { "animatedShouts", animatedShouts }, { "restoreVoiceSlot", restoreVoiceSlot },
            { "hudEnabled", hudEnabled }, { "hudX", hudX }, { "hudY", hudY }, { "hudScale", hudScale },
            { "hudOpacity", hudOpacity }, { "hudFadeSec", hudFadeSec }, { "hudShowCooldown", hudShowCooldown },
            { "layoutScope", layoutScope == LayoutScope::kPerSave ? "perSave" : "global" },
             { "hideInFavorites", hideInFavorites }, { "hideInMagic", hideInMagic },
        };
    }

    void Settings::FromJson(const nlohmann::json& j)
    {
        slots = std::clamp(j.value("slots", slots), 1, 20);
        radius = std::clamp(j.value("radius", radius), 80.0f, 600.0f);
        thickness = std::clamp(j.value("thickness", thickness), 20.0f, 300.0f);
        openAnimMs = std::clamp(j.value("openAnimMs", openAnimMs), 0.0f, 1000.0f);
        colorByMod = j.value("colorByMod", colorByMod);
        mouseSensitivity = std::clamp(j.value("mouseSensitivity", mouseSensitivity), 0.1f, 5.0f);
        invertMouseY = j.value("invertMouseY", invertMouseY);
        includeShouts = j.value("includeShouts", includeShouts);
        includeGreaterPowers = j.value("includeGreaterPowers", includeGreaterPowers);
        includeLesserPowers = j.value("includeLesserPowers", includeLesserPowers);
        includeSpells = j.value("includeSpells", includeSpells);
        equipOnlyVoice = j.value("equipOnlyVoice", equipOnlyVoice);
        autoCastGreaterPowers = j.value("autoCastGreaterPowers", autoCastGreaterPowers);
        includeFavorites = j.value("includeFavorites", includeFavorites);
        favoritesMagic = j.value("favoritesMagic", favoritesMagic);
        favoritesItems = j.value("favoritesItems", favoritesItems);
        favoritesDedupe = j.value("favoritesDedupe", favoritesDedupe);
        favoritesFirst = j.value("favoritesFirst", favoritesFirst);
        favoritesHand = std::clamp(j.value("favoritesHand", favoritesHand), 0, 2);
        const auto key = j.value("openKey", openKey);
        if (key > 0 && key < 0x100 && key != 0x01) {  // keyboard scancode, never Esc
            openKey = key;
        }
        gamepadKey = j.value("gamepadKey", gamepadKey);
        gamepadHoldMs = std::clamp(j.value("gamepadHoldMs", gamepadHoldMs), 100.0f, 2000.0f);
        tapMs = std::clamp(j.value("tapMs", tapMs), 50.0f, 1000.0f);
        const auto ok = j.value("optionsKey", optionsKey);
        optionsKey = (ok < 0x100 && ok != 0x01 && ok != openKey) ? ok : 0;  // 0 = unbound
        const auto og = j.value("optionsGamepadKey", optionsGamepadKey);
        optionsGamepadKey = og != gamepadKey ? og : 0;
        castDebounceMs = std::clamp(j.value("castDebounceMs", castDebounceMs), 0.0f, 3000.0f);
        blockMidair = j.value("blockMidair", blockMidair);
        blockSwimming = j.value("blockSwimming", blockSwimming);
        blockMounted = j.value("blockMounted", blockMounted);
        blockSitting = j.value("blockSitting", blockSitting);
        blockAttacking = j.value("blockAttacking", blockAttacking);
        animatedShouts = j.value("animatedShouts", animatedShouts);
        restoreVoiceSlot = j.value("restoreVoiceSlot", restoreVoiceSlot);
        hudEnabled = j.value("hudEnabled", hudEnabled);
        hudX = std::clamp(j.value("hudX", hudX), 0.0f, 1.0f);
        hudY = std::clamp(j.value("hudY", hudY), 0.0f, 1.0f);
        hudScale = std::clamp(j.value("hudScale", hudScale), 0.5f, 2.0f);
        hudOpacity = std::clamp(j.value("hudOpacity", hudOpacity), 0.1f, 1.0f);
        hudFadeSec = std::clamp(j.value("hudFadeSec", hudFadeSec), 0.0f, 60.0f);
        hudShowCooldown = j.value("hudShowCooldown", hudShowCooldown);
        layoutScope = j.value("layoutScope", std::string("global")) == "perSave" ? LayoutScope::kPerSave : LayoutScope::kGlobal;
        hideInFavorites = j.value("hideInFavorites", hideInFavorites);
        hideInMagic = j.value("hideInMagic", hideInMagic);
    }

    void Settings::Load()
    {
        const auto path = Dir() / "settings.json";
        std::error_code ec;
        if (!std::filesystem::exists(path, ec)) {
            Save();
            return;
        }
        try {
            std::ifstream in(path);
            FromJson(nlohmann::json::parse(in, nullptr, true, true));
            logger::info("settings loaded from {}", path.string());
        } catch (const std::exception& e) {
            logger::warn("settings.json unreadable ({}); using defaults", e.what());
        }
    }

    void Settings::Save() const
    {
        const auto dir = Dir();
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        const auto tmp = dir / "settings.json.tmp";
        {
            std::ofstream out(tmp, std::ios::trunc);
            out << ToJson().dump(2);
        }
        std::filesystem::rename(tmp, dir / "settings.json", ec);  // atomic replace
    }
}
