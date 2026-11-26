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

#include "Layout.h"
#include "Settings.h"

namespace AW
{
    std::optional<FormRef> FormRef::From(const RE::TESForm* a_form)
    {
        if (!a_form) {
            return std::nullopt;
        }
        const auto* file = a_form->GetFile(0);
        if (!file) {
            return std::nullopt;  // generated forms (0xFF) cannot be stored portably
        }
        return FormRef{ std::string(file->GetFilename()), a_form->GetLocalFormID() };
    }

    RE::TESForm* FormRef::Resolve() const
    {
        auto* dh = RE::TESDataHandler::GetSingleton();
        return dh ? dh->LookupForm(localID, plugin) : nullptr;
    }

    namespace
    {
        nlohmann::json RefsToJson(const std::vector<FormRef>& a_refs)
        {
            auto arr = nlohmann::json::array();
            for (const auto& r : a_refs) {
                arr.push_back({ { "plugin", r.plugin }, { "id", std::format("{:06X}", r.localID) } });
            }
            return arr;
        }

        std::vector<FormRef> RefsFromJson(const nlohmann::json& a_j)
        {
            std::vector<FormRef> out;
            if (!a_j.is_array()) {
                return out;
            }
            for (const auto& v : a_j) {
                try {
                    FormRef r{ v.at("plugin").get<std::string>(), static_cast<RE::FormID>(std::stoul(v.at("id").get<std::string>(), nullptr, 16)) };
                    if (!r.plugin.empty() && std::ranges::find(out, r) == out.end()) {
                        out.push_back(std::move(r));
                    }
                } catch (...) {
                }
            }
            return out;
        }
    }

    nlohmann::json Layout::ToJson() const { return { { "version", 1 }, { "pinned", RefsToJson(pinned) }, { "excluded", RefsToJson(excluded) } }; }

    void Layout::FromJson(const nlohmann::json& a_j)
    {
        pinned = RefsFromJson(a_j.value("pinned", nlohmann::json::array()));
        excluded = RefsFromJson(a_j.value("excluded", nlohmann::json::array()));
    }

    namespace Layouts
    {
        namespace
        {
            Layout     g_global;
            Layout     g_perSave;
            std::mutex g_lock;
        }

        std::mutex& Lock() { return g_lock; }
        Layout&     Global() { return g_global; }
        Layout&     PerSave() { return g_perSave; }
        Layout&     Active() { return Settings::Get().layoutScope == LayoutScope::kPerSave ? g_perSave : g_global; }

        void LoadGlobal()
        {
            const auto path = Settings::Dir() / "layout.json";
            std::error_code ec;
            if (!std::filesystem::exists(path, ec)) {
                return;
            }
            try {
                std::ifstream in(path);
                std::scoped_lock l(g_lock);
                g_global.FromJson(nlohmann::json::parse(in, nullptr, true, true));
            } catch (const std::exception& e) {
                logger::warn("layout.json unreadable ({})", e.what());
            }
        }

        void SaveGlobal()
        {
            const auto dir = Settings::Dir();
            std::error_code ec;
            std::filesystem::create_directories(dir, ec);
            nlohmann::json j;
            {
                std::scoped_lock l(g_lock);
                j = g_global.ToJson();
            }
            const auto tmp = dir / "layout.json.tmp";
            {
                std::ofstream out(tmp, std::ios::trunc);
                out << j.dump(2);
            }
            std::filesystem::rename(tmp, dir / "layout.json", ec);
        }

        void SaveActive()
        {
            if (Settings::Get().layoutScope == LayoutScope::kGlobal) {
                SaveGlobal();
            }
        }

        void Apply(std::vector<Entry>& a_entries)
        {
            std::scoped_lock l(g_lock);
            const Layout& lay = Active();
            const auto refOf = [](const Entry& e) { return FormRef::From(e.form); };
            std::erase_if(a_entries, [&](const Entry& e) {
                const auto r = refOf(e);
                return r && std::ranges::find(lay.excluded, *r) != lay.excluded.end();
            });
            std::vector<Entry> front;
            for (const auto& p : lay.pinned) {
                auto it = std::ranges::find_if(a_entries, [&](const Entry& e) { const auto r = refOf(e); return r && *r == p; });
                if (it != a_entries.end()) {
                    front.push_back(std::move(*it));
                    a_entries.erase(it);
                }
            }
            a_entries.insert(a_entries.begin(), std::make_move_iterator(front.begin()), std::make_move_iterator(front.end()));
        }
    }
}
