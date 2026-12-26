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

#include "SettingsUI.h"
#include "Detection.h"
#include "Layout.h"
#include "Settings.h"
#include "Wheel.h"

#include "MagelightUI_Mod.h"

namespace AW::SettingsUI
{
    namespace
    {
        constexpr const char* kModId = "AutoWheel";
        MAGELIGHT_API::MagelightMod g_mod;
        MAGELIGHT_API::ViewId       g_view = 0;
        std::atomic<bool>           g_ready{ false };

        std::string PagePath()
        {
            wchar_t buf[MAX_PATH]{};
            GetModuleFileNameW(nullptr, buf, MAX_PATH);
            const auto p = std::filesystem::path(buf).parent_path() / L"Data" / L"Magelight" / L"AutoWheel" / L"settings" / L"index.html";
            const auto u = p.u8string();
            return std::string(reinterpret_cast<const char*>(u.data()), u.size());
        }

        // Game thread: everything the page needs to render.
        nlohmann::json State()
        {
            Detector::Get().Rescan();
            const auto entries = Detector::Get().Snapshot();
            nlohmann::json list = nlohmann::json::array();
            std::scoped_lock l(Layouts::Lock());
            const Layout& lay = Layouts::Active();
            for (const auto& e : entries) {
                const auto ref = FormRef::From(e.form);
                const int pinIdx = ref ? static_cast<int>(std::ranges::find(lay.pinned, *ref) - lay.pinned.begin()) : -1;
                list.push_back({
                    { "name", e.name }, { "kind", e.label }, { "favorite", e.favorite }, { "plugin", e.plugin },
                    { "id", ref ? std::format("{:06X}", ref->localID) : "" },
                    { "color", std::format("#{:02X}{:02X}{:02X}", e.color & 0xFF, (e.color >> 8) & 0xFF, (e.color >> 16) & 0xFF) },
                    { "pinned", ref && pinIdx < static_cast<int>(lay.pinned.size()) ? pinIdx : -1 },
                    { "excluded", ref && std::ranges::find(lay.excluded, *ref) != lay.excluded.end() },
                });
            }
            return { { "settings", Settings::Get().ToJson() }, { "layout", lay.ToJson() }, { "entries", list }, { "version", AW_VERSION_STRING } };
        }

        void Push(const nlohmann::json& a_state, const char* a_toast)
        {
            if (!g_view || !g_mod) {
                return;
            }
            const std::string js = std::format("window.AutoWheel&&window.AutoWheel.load({},{});", a_state.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace),
                nlohmann::json(a_toast ? a_toast : "").dump());
            g_mod.v4()->InvokeJS(g_view, js.c_str());
        }

        // Render-thread listeners: copy the argument and hop to the game thread.
        void Post(void (*a_fn)(std::string&), const char* a_arg)
        {
            struct Job { void (*fn)(std::string&); std::string arg; };
            auto* job = new Job{ a_fn, a_arg ? a_arg : "" };
            g_mod.v4()->PostGameTask([](void* u) {
                std::unique_ptr<Job> j(static_cast<Job*>(u));
                try {
                    j->fn(j->arg);
                } catch (const std::exception& e) {
                    logger::error("settings page: {}", e.what());
                }
            }, job);
        }

        void OnReady(std::string&) { Push(State(), nullptr); }

        void OnSave(std::string& a_arg)
        {
            const auto j = nlohmann::json::parse(a_arg);
            const auto oldScope = Settings::Get().layoutScope;
            Settings::Get().FromJson(j.value("settings", nlohmann::json::object()));
            Settings::Get().Save();
            if (Settings::Get().layoutScope == oldScope && j.contains("layout")) {
                std::scoped_lock l(Layouts::Lock());
                Layouts::Active().FromJson(j["layout"]);
            }
            Layouts::SaveActive();
            const bool perSave = Settings::Get().layoutScope == LayoutScope::kPerSave;
            Push(State(), perSave ? "Saved. The per-save layout is written with your next game save." : "Saved.");
        }

        void OnDefaults(std::string&)
        {
            const auto old = Settings::Get();
            Settings::Get() = Settings{};
            Settings::Get().layoutScope = old.layoutScope;
            Settings::Get().optionsKey = old.optionsKey;  // never lock the player out of this menu
            Settings::Get().optionsGamepadKey = old.optionsGamepadKey;
            Settings::Get().Save();
            Push(State(), "Settings reset to defaults (layout and options-menu key kept).");
        }

        void OnClose(std::string&)
        {
            if (g_mod) {
                g_mod.v4()->ReleaseUIMode(g_mod.id());
                g_mod.v4()->ShowView(g_view, false);
            }
        }

        struct V2
        {
            float x, y;  // ImVec2 ABI
        };

        std::string KeyName(std::uint32_t a_code)
        {
            static const char* names[0x100]{};
            static bool        init = false;
            if (!init) {
                init = true;
                const char* row1 = "1234567890";
                static std::string store[0x100];
                for (int i = 0; i < 10; ++i) store[0x02 + i] = std::string(1, row1[i]);
                const char* q = "QWERTYUIOP"; for (int i = 0; i < 10; ++i) store[0x10 + i] = std::string(1, q[i]);
                const char* a = "ASDFGHJKL";  for (int i = 0; i < 9; ++i) store[0x1E + i] = std::string(1, a[i]);
                const char* z = "ZXCVBNM";    for (int i = 0; i < 7; ++i) store[0x2C + i] = std::string(1, z[i]);
                for (int i = 0; i < 10; ++i) store[0x3B + i] = "F" + std::to_string(i + 1);
                store[0x57] = "F11"; store[0x58] = "F12";
                store[0x0C] = "-"; store[0x0D] = "="; store[0x0E] = "Backspace"; store[0x0F] = "Tab"; store[0x1A] = "["; store[0x1B] = "]";
                store[0x1C] = "Enter"; store[0x1D] = "Left Ctrl"; store[0x27] = ";"; store[0x28] = "'"; store[0x29] = "`"; store[0x2A] = "Left Shift";
                store[0x2B] = "\\"; store[0x33] = ","; store[0x34] = "."; store[0x35] = "/"; store[0x36] = "Right Shift"; store[0x37] = "Num *";
                store[0x38] = "Left Alt"; store[0x39] = "Space"; store[0x3A] = "Caps Lock";
                const char* np[] = { "Num 7", "Num 8", "Num 9", "Num -", "Num 4", "Num 5", "Num 6", "Num +", "Num 1", "Num 2", "Num 3", "Num 0", "Num ." };
                for (int i = 0; i < 13; ++i) store[0x47 + i] = np[i];
                store[0x9C] = "Num Enter"; store[0x9D] = "Right Ctrl"; store[0xB5] = "Num /"; store[0xB8] = "Right Alt"; store[0xC7] = "Home";
                store[0xC8] = "Up"; store[0xC9] = "Page Up"; store[0xCB] = "Left"; store[0xCD] = "Right"; store[0xCF] = "End"; store[0xD0] = "Down";
                store[0xD1] = "Page Down"; store[0xD2] = "Insert"; store[0xD3] = "Delete";
                for (int i = 0; i < 0x100; ++i) names[i] = store[i].empty() ? nullptr : store[i].c_str();
            }
            if (a_code == 0) return "Unbound";
            if (a_code < 0x100 && names[a_code]) return names[a_code];
            return std::format("Key 0x{:02X}", a_code);
        }

        std::string PadName(std::uint32_t a_code)
        {
            switch (a_code) {
            case 0: return "Unbound";
            case 0x0001: return "D-pad up";
            case 0x0002: return "D-pad down";
            case 0x0004: return "D-pad left";
            case 0x0008: return "D-pad right";
            case 0x0010: return "Start";
            case 0x0020: return "Back";
            case 0x0040: return "Left stick click";
            case 0x0080: return "Right stick click";
            case 0x0100: return "LB";
            case 0x0200: return "RB";
            case 0x1000: return "A";
            case 0x2000: return "B";
            case 0x4000: return "X";
            case 0x8000: return "Y";
            case 0x0009: return "LT";
            case 0x000A: return "RT";
            default: return std::format("Button 0x{:04X}", a_code);
            }
        }

        // Minimal SMF page "AutoWheel": shows the options-menu bind and lets the player set it.
        void __stdcall SmfPage()
        {
            using Text_t = void (*)(const char*, const char*);
            using ButtonVec_t = bool (*)(const char*, V2);
            using SameLine_t = void (*)(float, float);
            using Sep_t = void (*)();
            using Check_t = bool (*)(const char*, bool*);
            static auto mod = GetModuleHandleW(L"SKSEMenuFramework");
            static auto text = mod ? reinterpret_cast<Text_t>(GetProcAddress(mod, "igTextUnformatted")) : nullptr;
            static auto btn = mod ? reinterpret_cast<ButtonVec_t>(GetProcAddress(mod, "igButton")) : nullptr;
            static auto same = mod ? reinterpret_cast<SameLine_t>(GetProcAddress(mod, "igSameLine")) : nullptr;
            static auto sep = mod ? reinterpret_cast<Sep_t>(GetProcAddress(mod, "igSeparator")) : nullptr;
            static auto check = mod ? reinterpret_cast<Check_t>(GetProcAddress(mod, "igCheckbox")) : nullptr;
            if (!text || !btn) {
                return;
            }
            const auto T = [&](const std::string& a_s) { text(a_s.c_str(), nullptr); };
            const auto Same = [&]() { if (same) same(0.0f, -1.0f); };
            auto&      s = Settings::Get();

            T("AutoWheel " AW_VERSION_STRING);
            T(std::format("Wheel: {} (keyboard), hold {} (gamepad)", KeyName(s.openKey), PadName(s.gamepadKey)));
            if (sep) sep();
            T("Open options menu");
            T(std::format("  Keyboard: {}", KeyName(s.optionsKey)));
            Same();
            if (btn("Set key##aw_kb", { 0.0f, 0.0f })) {
                Wheel::ArmCapture(Wheel::Capture::kKeyboard);
            }
            Same();
            if (btn("Clear##aw_kb", { 0.0f, 0.0f })) {
                s.optionsKey = 0;
                s.Save();
            }
            T(std::format("  Gamepad: {}", PadName(s.optionsGamepadKey)));
            Same();
            if (btn("Set button##aw_pad", { 0.0f, 0.0f })) {
                Wheel::ArmCapture(Wheel::Capture::kGamepad);
            }
            Same();
            if (btn("Clear##aw_pad", { 0.0f, 0.0f })) {
                s.optionsGamepadKey = 0;
                s.Save();
            }
            if (sep) sep();
            const auto Box = [&](const char* a_label, bool& a_value, bool a_rescan) {
                if (!check) {
                    T(std::format("{}: {}", a_label, a_value ? "on" : "off"));
                    return;
                }
                bool v = a_value;
                if (check(a_label, &v)) {
                    a_value = v;
                    s.Save();
                    if (a_rescan) {
                        SKSE::GetTaskInterface()->AddTask([]() { Detector::Get().Rescan(); });
                    }
                }
            };
            T("Favorites");
            Box("Add Favorites-menu items and magic to the wheel##aw_fav", s.includeFavorites, true);
            Box("Favorited spells, powers and shouts##aw_favm", s.favoritesMagic, true);
            Box("Favorited items##aw_favi", s.favoritesItems, true);
            if (sep) sep();
            T("Hide wheel entries in game menus (display only; nothing is unfavorited)");
            Box("Hide from the Favorites menu##aw_hfav", s.hideInFavorites, false);
            Box("Hide spells, powers and shouts from the Magic menu##aw_hmag", s.hideInMagic, false);
            if (sep) sep();
            T("Wheel contents");
            Box("Shouts##aw_sh", s.includeShouts, true);
            Box("Greater powers##aw_gp", s.includeGreaterPowers, true);
            Box("Lesser powers##aw_lp", s.includeLesserPowers, true);
            Box("Spells##aw_sp", s.includeSpells, true);
            Box("Colour by source mod##aw_col", s.colorByMod, false);
            if (sep) sep();
            T("Casting");
            Box("Equip shouts and powers only (don't auto-cast)##aw_eqv", s.equipOnlyVoice, false);
            Box("Auto-cast greater powers (once a day)##aw_agp", s.autoCastGreaterPowers, false);
            Box("Shout through the shout animation##aw_anim", s.animatedShouts, false);
            Box("Restore previous power after a shout##aw_rv", s.restoreVoiceSlot, false);
            Box("Block while jumping or falling##aw_bm", s.blockMidair, false);
            Box("Block while mounted##aw_bmo", s.blockMounted, false);
            Box("Block while sitting / furniture##aw_bs", s.blockSitting, false);
            Box("Block during attack / cast animations##aw_ba", s.blockAttacking, false);
            Box("Block while swimming##aw_bsw", s.blockSwimming, false);
            if (sep) sep();
            T("HUD");
            Box("Show HUD widget##aw_hud", s.hudEnabled, false);
            Box("Cooldown sweep##aw_hudcd", s.hudShowCooldown, false);
            T("Sizes, positions and the entry list are in the options menu (Magelight).");
            const auto cap = Wheel::Capturing();
            const auto msg = Wheel::LastCaptureMessage();
            if (cap != Wheel::Capture::kNone || !msg.empty()) {
                T(msg);
            }
            if (sep) sep();
            T(g_mod ? (g_view ? "Options menu: Magelight UI page (ready)." : "Options menu: Magelight UI page failed to load (see AutoWheel.log).") :
                      "Magelight UI 1.1+ not found: the options menu is unavailable; edit settings.json.");
            T("Also editable in settings.json: optionsKey (DirectInput scancode), optionsGamepadKey (button mask); 0 = unbound.");
        }
    }

    void Open()
    {
        if (!g_mod || !g_view) {
            RE::SendHUDMessage::ShowHUDMessage("AutoWheel options need Magelight UI 1.1+. Use the AutoWheel page in SKSE Menu Framework or settings.json.", nullptr, true);
            return;
        }
        Wheel::Close();
        const auto r = g_mod.v4()->RequestUIMode(g_view, MAGELIGHT_API::kUIModeFlagQueue);
        if (r != MAGELIGHT_API::Result::Ok) {
            logger::warn("settings page: RequestUIMode refused ({})", static_cast<int>(r));
        }
        if (g_ready) {
            Push(State(), nullptr);
        }
    }

    void Install()
    {
        // SMF entry: header "AutoWheel" with one page "Settings". A render function on a top-level
        // path ("AutoWheel" alone) is never called by SMF: top-level nodes are collapsing headers only.
        if (auto* mod = GetModuleHandleW(L"SKSEMenuFramework")) {
            using Add_t = void (*)(const char*, void(__stdcall*)());
            if (auto add = reinterpret_cast<Add_t>(GetProcAddress(mod, "AddSectionItem"))) {
                add("AutoWheel/Settings", SmfPage);  // SMF only renders pages under a top-level header
            }
        }
        if (!g_mod.acquire(kModId, "AutoWheel", 1, 1, 0)) {
            logger::warn("Magelight UI 1.1+ not found: settings page disabled (wheel still works; edit settings.json)");
            return;
        }
        if (g_mod.v4()->hostVersionNumber < 3001) {
            logger::warn("Magelight UI too old for PostGameTask; settings page disabled");
            g_mod.release();
            return;
        }
        const auto page = PagePath();
        MAGELIGHT_API::MagelightMod::ViewOpts opts{};
        opts.fullscreen = true;
        opts.onDomReady = [](MAGELIGHT_API::ViewId) { g_ready = true; };
        g_view = g_mod.createView("settings", page.c_str(), MAGELIGHT_API::Layer::Panel, opts);
        if (!g_view) {
            logger::error("settings page: view refused - {}", g_mod.v4()->GetLastErrorMessage(g_mod.id()));
            return;
        }
        auto* v4 = g_mod.v4();
        v4->RegisterJSListenerEx(g_view, "aw_ready", [](MAGELIGHT_API::ViewId, const char* a, void*) { Post(OnReady, a); }, nullptr);
        v4->RegisterJSListenerEx(g_view, "aw_save", [](MAGELIGHT_API::ViewId, const char* a, void*) { Post(OnSave, a); }, nullptr);
        v4->RegisterJSListenerEx(g_view, "aw_defaults", [](MAGELIGHT_API::ViewId, const char* a, void*) { Post(OnDefaults, a); }, nullptr);
        v4->RegisterJSListenerEx(g_view, "aw_close", [](MAGELIGHT_API::ViewId, const char* a, void*) { Post(OnClose, a); }, nullptr);
        logger::info("settings page ready (Magelight host {})", v4->hostVersionNumber);
    }
}
