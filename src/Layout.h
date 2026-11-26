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

#pragma once
#include "Detection.h"

namespace AW
{
    // A form reference that survives load-order changes: source plugin + local form ID.
    struct FormRef
    {
        std::string   plugin;
        RE::FormID    localID{ 0 };
        bool operator==(const FormRef&) const = default;
        static std::optional<FormRef> From(const RE::TESForm* a_form);
        RE::TESForm*                  Resolve() const;
    };

    // What the player changed about the wheel: entries pinned to the front (in order)
    // and entries kept off the wheel. Everything else is placed by the smart sort.
    struct Layout
    {
        std::vector<FormRef> pinned;
        std::vector<FormRef> excluded;

        nlohmann::json ToJson() const;
        void           FromJson(const nlohmann::json& a_j);
        void           Clear() { pinned.clear(); excluded.clear(); }
    };

    // Two stores: one global layout (layout.json under My Games) and one per-save layout
    // (SKSE co-save). Settings::layoutScope picks which one the wheel and settings page use.
    namespace Layouts
    {
        Layout& Global();
        Layout& PerSave();
        Layout& Active();
        void    LoadGlobal();
        void    SaveGlobal();
        void    SaveActive();  // global: writes layout.json; per-save: written on the next game save
        // Applies the active layout to a smart-sorted list (drops excluded, moves pinned to the front).
        void    Apply(std::vector<Entry>& a_entries);
        std::mutex& Lock();
    }
}
