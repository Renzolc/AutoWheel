// Renzo-AutoWheel - radial quick-cast wheel for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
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

#include "Detection.h"
#include "Settings.h"

namespace AW
{
    namespace
    {
        std::uint32_t Fnv1a(std::string_view a_text)
        {
            std::uint32_t h = 2166136261u;
            for (const char c : a_text) {
                h ^= static_cast<std::uint8_t>(std::tolower(static_cast<unsigned char>(c)));
                h *= 16777619u;
            }
            return h;
        }

        // Stable per-plugin colour: hue from a hash of the plugin name.
        std::uint32_t PluginColor(std::string_view a_plugin)
        {
            const float h = static_cast<float>(Fnv1a(a_plugin) % 360u) / 60.0f;
            const float s = 0.55f, v = 0.88f;
            const float c = v * s;
            const float x = c * (1.0f - std::fabs(std::fmod(h, 2.0f) - 1.0f));
            float       r = 0, g = 0, b = 0;
            switch (static_cast<int>(h)) {
            case 0: r = c; g = x; break;
            case 1: r = x; g = c; break;
            case 2: g = c; b = x; break;
            case 3: g = x; b = c; break;
            case 4: r = x; b = c; break;
            default: r = c; b = x; break;
            }
            const float m = v - c;
            const auto  to8 = [&](float f) { return static_cast<std::uint32_t>(std::clamp((f + m) * 255.0f, 0.0f, 255.0f)); };
            return (0xFFu << 24) | (to8(b) << 16) | (to8(g) << 8) | to8(r);
        }

        int PluginRank(std::string_view a_plugin)
        {
            static constexpr std::array<std::string_view, 5> base{ "Skyrim.esm", "Update.esm", "Dawnguard.esm", "HearthFires.esm", "Dragonborn.esm" };
            for (std::size_t i = 0; i < base.size(); ++i) {
                if (_stricmp(base[i].data(), std::string(a_plugin).c_str()) == 0) {
                    return static_cast<int>(i);
                }
            }
            return 100;
        }

        std::string SourcePlugin(const RE::TESForm* a_form)
        {
            if (const auto* file = a_form->GetFile(0)) {
                return std::string(file->GetFilename());
            }
            return "Generated";
        }

        std::optional<Kind> Classify(const RE::SpellItem* a_spell)
        {
            using T = RE::MagicSystem::SpellType;
            const auto& s = Settings::Get();
            switch (a_spell->GetSpellType()) {
            case T::kPower:
                return s.includeGreaterPowers ? std::optional{ Kind::kGreaterPower } : std::nullopt;
            case T::kLesserPower:
                return s.includeLesserPowers ? std::optional{ Kind::kLesserPower } : std::nullopt;
            case T::kSpell:
                return s.includeSpells ? std::optional{ Kind::kSpell } : std::nullopt;
            default:
                return std::nullopt;  // abilities, diseases, addictions, voice variations, etc.
            }
        }

        void AddForm(std::vector<Entry>& a_out, RE::TESForm* a_form, Kind a_kind)
        {
            if (!a_form) {
                return;
            }
            for (const auto& e : a_out) {
                if (e.formID == a_form->GetFormID()) {
                    return;
                }
            }
            const char* name = a_form->GetName();
            if (!name || !*name) {
                return;
            }
            Entry e;
            e.formID = a_form->GetFormID();
            e.form = a_form;
            e.kind = a_kind;
            e.name = name;
            e.plugin = SourcePlugin(a_form);
            e.pluginRank = PluginRank(e.plugin);
            e.color = PluginColor(e.plugin);
            e.label = KindName(a_kind);
            a_out.push_back(std::move(e));
        }

        constexpr std::uint32_t kFavoriteColor = 0xFF4DB8E6;  // gold (ABGR)

        void AddFavorite(std::vector<Entry>& a_out, RE::TESForm* a_form, Kind a_kind, std::string a_label, std::string a_name)
        {
            if (!a_form || a_name.empty()) {
                return;
            }
            const auto& s = Settings::Get();
            for (const auto& e : a_out) {
                if (e.formID == a_form->GetFormID() && (e.favorite || s.favoritesDedupe)) {
                    return;
                }
            }
            Entry e;
            e.formID = a_form->GetFormID();
            e.form = a_form;
            e.kind = a_kind;
            e.name = std::move(a_name);
            e.plugin = SourcePlugin(a_form);
            e.pluginRank = s.favoritesFirst ? -1 : 1000;
            e.color = kFavoriteColor;
            e.favorite = true;
            e.label = "Favorite: " + a_label;
            a_out.push_back(std::move(e));
        }

        const char* ItemLabel(RE::TESBoundObject* a_obj)
        {
            if (a_obj->IsWeapon()) return "Weapon";
            if (a_obj->IsArmor()) return "Armor";
            if (a_obj->IsAmmo()) return "Ammo";
            if (auto* al = a_obj->As<RE::AlchemyItem>()) return al->IsFood() ? "Food" : (al->IsPoison() ? "Poison" : "Potion");
            if (a_obj->Is(RE::FormType::Scroll)) return "Scroll";
            if (a_obj->Is(RE::FormType::Ingredient)) return "Ingredient";
            if (a_obj->Is(RE::FormType::Light)) return "Torch";
            if (a_obj->Is(RE::FormType::Misc)) return "Misc";  // Campfire kits etc.: "used" like from the inventory
            return nullptr;  // books, keys: not usable from the wheel
        }

        void AddFavorites(std::vector<Entry>& a_out, RE::PlayerCharacter* a_player)
        {
            const auto& s = Settings::Get();
            if (!s.includeFavorites) {
                return;
            }
            if (s.favoritesMagic) {
                if (auto* mf = RE::MagicFavorites::GetSingleton()) {
                    for (auto* f : mf->spells) {
                        if (!f) {
                            continue;
                        }
                        if (auto* sh = f->As<RE::TESShout>()) {
                            AddFavorite(a_out, sh, Kind::kShout, "Shout", sh->GetName());
                        } else if (auto* sp = f->As<RE::SpellItem>()) {
                            using T = RE::MagicSystem::SpellType;
                            const auto t = sp->GetSpellType();
                            const Kind k = t == T::kPower ? Kind::kGreaterPower : t == T::kLesserPower ? Kind::kLesserPower : Kind::kSpell;
                            if (t == T::kPower || t == T::kLesserPower || t == T::kSpell) {
                                AddFavorite(a_out, sp, k, KindName(k), sp->GetName());
                            }
                        }
                    }
                }
            }
            if (s.favoritesItems) {
                for (auto& [obj, data] : a_player->GetInventory()) {
                    auto& [count, entry] = data;
                    if (!obj || count <= 0 || !entry || !entry->IsFavorited()) {
                        continue;
                    }
                    const char* label = ItemLabel(obj);
                    if (!label) {
                        continue;
                    }
                    const char* dn = entry->GetDisplayName();
                    std::string name = dn && *dn ? dn : (obj->GetName() ? obj->GetName() : "");
                    if (count > 1) {
                        name += std::format(" ({})", count);
                    }
                    AddFavorite(a_out, obj, Kind::kItem, label, std::move(name));
                }
            }
        }

        void AddSpellList(std::vector<Entry>& a_out, const RE::TESSpellList::SpellData* a_data)
        {
            if (!a_data) {
                return;
            }
            for (std::uint32_t i = 0; a_data->spells && i < a_data->numSpells; ++i) {
                if (auto* sp = a_data->spells[i]; sp) {
                    if (auto k = Classify(sp)) {
                        AddForm(a_out, sp, *k);
                    }
                }
            }
            if (Settings::Get().includeShouts) {
                for (std::uint32_t i = 0; a_data->shouts && i < a_data->numShouts; ++i) {
                    AddForm(a_out, a_data->shouts[i], Kind::kShout);
                }
            }
        }
    }

    const char* KindName(Kind a_kind)
    {
        switch (a_kind) {
        case Kind::kShout: return "Shout";
        case Kind::kGreaterPower: return "Power";
        case Kind::kLesserPower: return "Lesser Power";
        case Kind::kItem: return "Item";
        default: return "Spell";
        }
    }

    Detector& Detector::Get()
    {
        static Detector d;
        return d;
    }

    bool Detector::Rescan()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            return false;
        }
        std::vector<Entry> found;
        // 1) Spells added at runtime (quests, books, mod scripts, SPID-style distributors).
        for (auto* sp : player->GetActorRuntimeData().addedSpells) {
            if (sp) {
                if (auto k = Classify(sp)) {
                    AddForm(found, sp, *k);
                }
            }
        }
        // 2) Base actor list: learned shouts live here, plus start spells.
        if (auto* npc = player->GetActorBase(); npc && npc->actorEffects) {
            AddSpellList(found, npc->actorEffects);
        }
        // 3) Racial powers (Highborn, Battle Cry, ...).
        if (auto* race = player->GetRace(); race && race->actorEffects) {
            AddSpellList(found, race->actorEffects);
        }

        // 4) Favorites menu (optional), as their own group.
        AddFavorites(found, player);

        // Smart sort: Favorites group (first or last), vanilla masters, then by source plugin, then type, then name.
        std::ranges::sort(found, [](const Entry& a, const Entry& b) {
            if (a.pluginRank != b.pluginRank) return a.pluginRank < b.pluginRank;
            if (a.favorite != b.favorite) return a.favorite;
            if (a.favorite) {
                if (a.kind != b.kind) return a.kind < b.kind;
                return _stricmp(a.name.c_str(), b.name.c_str()) < 0;
            }
            if (int c = _stricmp(a.plugin.c_str(), b.plugin.c_str()); c != 0) return c < 0;
            if (a.kind != b.kind) return a.kind < b.kind;
            return _stricmp(a.name.c_str(), b.name.c_str()) < 0;
        });

        std::uint64_t sig = 1469598103934665603ull;
        for (const auto& e : found) {
            sig = (sig ^ e.formID ^ (e.favorite ? 0x80000000ull << 1 : 0)) * 1099511628211ull;
            sig = (sig ^ std::hash<std::string>{}(e.name)) * 1099511628211ull;  // item counts change the label
        }

        std::scoped_lock l(m_lock);
        const bool changed = sig != m_signature;
        if (changed) {
            logger::info("detection: {} entries (was {})", found.size(), m_entries.size());
            for (const auto& e : found) {
                logger::debug("  {:08X} {} [{}] {}", e.formID, e.name, e.label, e.plugin);
            }
        }
        m_entries = std::move(found);
        m_signature = sig;
        return changed;
    }

    std::vector<Entry> Detector::Snapshot() const
    {
        std::scoped_lock l(m_lock);
        return m_entries;
    }
}
