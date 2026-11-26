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

#include "MenuHider.h"
#include <unordered_set>
#include "Detection.h"
#include "Layout.h"
#include "Settings.h"

namespace AW::MenuHider
{
    namespace
    {
        enum class Which : std::uint8_t { kMagic, kFavorites };

        std::mutex                     g_lock;  // guards the hidden sets (game thread writes, UI thread reads)
        std::unordered_set<RE::FormID> g_hideMagic;
        std::unordered_set<RE::FormID> g_hideFavorites;

        // SkyUI list processor: called by BasicList::InvalidateData after SkyUI's own processors,
        // with the list as the only argument. Runs on the UI thread.
        class Processor : public RE::GFxFunctionHandler
        {
        public:
            explicit Processor(Which a_which) : which(a_which) {}

            void Call(Params& a_params) override
            {
                if (a_params.argCount < 1 || !a_params.args[0].IsObject()) {
                    return;
                }
                RE::GFxValue list = a_params.args[0];
                RE::GFxValue entries;
                if (!list.GetMember("entryList", &entries) || !entries.IsArray()) {
                    return;
                }
                std::scoped_lock l(g_lock);
                const auto& hide = which == Which::kMagic ? g_hideMagic : g_hideFavorites;
                if (hide.empty()) {
                    return;
                }
                const auto n = entries.GetArraySize();
                for (std::uint32_t i = 0; i < n; ++i) {
                    RE::GFxValue e, id;
                    if (!entries.GetElement(i, &e) || !e.IsObject() || !e.GetMember("formId", &id) || !id.IsNumber()) {
                        continue;
                    }
                    const auto formID = static_cast<RE::FormID>(static_cast<std::uint64_t>(id.GetNumber()) & 0xFFFFFFFFull);
                    if (hide.contains(formID)) {
                        e.SetMember("filterFlag", 0.0);  // excluded by every SkyUI category / group filter
                    }
                }
            }

            Which which;
        };

        Processor g_magicProc{ Which::kMagic };
        Processor g_favProc{ Which::kFavorites };

        // Game thread: recompute what is on the wheel right now.
        void Refresh()
        {
            const auto& s = Settings::Get();
            std::unordered_set<RE::FormID> magic, fav;
            if (s.hideInMagic || s.hideInFavorites) {
                Detector::Get().Rescan();
                auto entries = Detector::Get().Snapshot();
                Layouts::Apply(entries);  // drops entries the player excluded from the wheel
                for (const auto& e : entries) {
                    if (s.hideInFavorites) {
                        fav.insert(e.formID);
                    }
                    if (s.hideInMagic && e.kind != Kind::kItem) {
                        magic.insert(e.formID);
                    }
                }
            }
            std::scoped_lock l(g_lock);
            g_hideMagic = std::move(magic);
            g_hideFavorites = std::move(fav);
        }

        bool Hidden(Which a_which)
        {
            std::scoped_lock l(g_lock);
            return !(a_which == Which::kMagic ? g_hideMagic : g_hideFavorites).empty();
        }

        // UI thread: find the SkyUI item list and attach the processor once per menu instance.
        bool Attach(Which a_which)
        {
            auto* ui = RE::UI::GetSingleton();
            if (!ui) {
                return true;
            }
            const auto name = a_which == Which::kMagic ? RE::MagicMenu::MENU_NAME : RE::FavoritesMenu::MENU_NAME;
            auto menu = ui->GetMenu(name);
            if (!menu || !menu->uiMovie) {
                return true;  // menu already closed: stop retrying
            }
            auto* movie = menu->uiMovie.get();
            static constexpr std::array magicPaths{ "_root.Menu_mc.inventoryLists.itemList" };
            static constexpr std::array favPaths{ "_root.MenuHolder.Menu_mc.itemList", "_root.Menu_mc.itemList" };
            RE::GFxValue list;
            bool         found = false;
            const auto   tryPaths = [&](const auto& a_paths) {
                for (const char* p : a_paths) {
                    if (movie->GetVariable(&list, p) && list.IsObject() && list.HasMember("addDataProcessor")) {
                        return true;
                    }
                }
                return false;
            };
            found = a_which == Which::kMagic ? tryPaths(magicPaths) : tryPaths(favPaths);
            if (!found) {
                return false;  // not loaded yet (or not a SkyUI layout)
            }
            RE::GFxValue marker;
            if (list.GetMember("_renzoAutoWheel", &marker) && marker.IsBool() && marker.GetBool()) {
                return true;
            }
            RE::GFxValue proc, fn;
            movie->CreateObject(&proc);
            movie->CreateFunction(&fn, a_which == Which::kMagic ? static_cast<RE::GFxFunctionHandler*>(&g_magicProc) : &g_favProc);
            if (!proc.IsObject() || !fn.IsObject()) {
                return true;
            }
            proc.SetMember("processList", fn);
            list.Invoke("addDataProcessor", nullptr, &proc, 1);
            list.SetMember("_renzoAutoWheel", true);
            list.Invoke("InvalidateData");
            logger::info("menu hider: attached to the {} list", a_which == Which::kMagic ? "Magic menu" : "Favorites menu");
            return true;
        }

        void AttachWithRetry(Which a_which, int a_triesLeft)
        {
            auto* tasks = SKSE::GetTaskInterface();
            if (!tasks) {
                return;
            }
            tasks->AddUITask([a_which, a_triesLeft]() {
                if (Attach(a_which)) {
                    return;
                }
                if (a_triesLeft <= 0) {
                    logger::info("menu hider: no SkyUI item list in the {} (not hidden there)", a_which == Which::kMagic ? "Magic menu" : "Favorites menu");
                    return;
                }
                std::thread([a_which, a_triesLeft]() {
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                    AttachWithRetry(a_which, a_triesLeft - 1);
                }).detach();
            });
        }

        class MenuSink : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (!a_event || !a_event->opening) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const auto& s = Settings::Get();
                const bool  magic = a_event->menuName == RE::MagicMenu::MENU_NAME && s.hideInMagic;
                const bool  fav = a_event->menuName == RE::FavoritesMenu::MENU_NAME && s.hideInFavorites;
                if (!magic && !fav) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                Refresh();
                const auto which = magic ? Which::kMagic : Which::kFavorites;
                if (Hidden(which)) {
                    AttachWithRetry(which, 40);  // up to ~2 s for the menu's ActionScript to initialise
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };
    }

    void Install()
    {
        static MenuSink sink;
        if (auto* ui = RE::UI::GetSingleton()) {
            ui->AddEventSink<RE::MenuOpenCloseEvent>(&sink);
            logger::info("menu hider installed (favorites={}, magic={})", Settings::Get().hideInFavorites, Settings::Get().hideInMagic);
        }
    }
}
