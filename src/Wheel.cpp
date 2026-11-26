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

#include "Wheel.h"
#include "Caster.h"
#include "Detection.h"
#include "Hud.h"
#include "Layout.h"
#include "Settings.h"
#include "SettingsUI.h"
#include "SmfBridge.h"

namespace AW::Wheel
{
    namespace
    {
        constexpr float kPi = 3.14159265358979f;
        constexpr std::uint32_t kGamepadDevice = static_cast<std::uint32_t>(RE::INPUT_DEVICE::kGamepad);

        enum class Source { kNone, kKeyboard, kGamepad };

        struct State
        {
            std::mutex         lock;           // guards entries
            std::vector<Entry> entries;        // snapshot taken when the wheel opens
            std::atomic<bool>  open{ false };
            std::atomic<int>   hovered{ -1 };
            std::atomic<int>   page{ 0 };
            Source             source{ Source::kNone };
            bool               sticky{ false };  // keyboard tap: stays open until click / key again
            float              heldFor{ 0.0f };  // seconds the open key has been held
            bool               gamepadArmed{ false };
            float              vx{ 0 }, vy{ 0 };  // selection vector (screen space, y down)
            float              anim{ 0.0f };      // 0..1 open animation (render thread)
        };
        State g;

        int PageCount(std::size_t a_n, int a_slots) { return a_n == 0 ? 1 : static_cast<int>((a_n + a_slots - 1) / a_slots); }

        void Open(Source a_src)
        {
            Detector::Get().Rescan();  // catches anything learned since the last open
            {
                std::scoped_lock l(g.lock);
                g.entries = Detector::Get().Snapshot();
                Layouts::Apply(g.entries);
            }
            Hud::Poke();
            g.source = a_src;
            g.vx = g.vy = 0.0f;
            g.hovered = -1;
            g.sticky = false;
            g.open = true;
        }

        void CloseImpl(bool a_cast)
        {
            if (!g.open) {
                return;
            }
            g.open = false;
            const int idx = g.hovered.load();
            if (!a_cast || idx < 0) {
                return;
            }
            Entry pick;
            {
                std::scoped_lock l(g.lock);
                const int slots = Settings::Get().slots;
                const std::size_t global = static_cast<std::size_t>(g.page * slots + idx);
                if (global >= g.entries.size()) {
                    return;
                }
                pick = g.entries[global];
            }
            SKSE::GetTaskInterface()->AddTask([id = pick.formID, kind = pick.kind, fav = pick.favorite]() { Caster::Use(id, kind, fav); });
        }

        void UpdateHover()
        {
            const float len = std::sqrt(g.vx * g.vx + g.vy * g.vy);
            int count = 0;
            {
                std::scoped_lock l(g.lock);
                const int slots = Settings::Get().slots;
                const int start = g.page * slots;
                count = std::clamp(static_cast<int>(g.entries.size()) - start, 0, slots);
            }
            if (count == 0 || len < 0.35f) {
                g.hovered = -1;
                return;
            }
            // Angle measured clockwise from 12 o'clock.
            float a = std::atan2(g.vx, -g.vy);
            if (a < 0) a += 2 * kPi;
            g.hovered = std::min(static_cast<int>(a / (2 * kPi / count)), count - 1);
        }

        void NudgeSelection(float a_dx, float a_dy, float a_scale)
        {
            g.vx = std::clamp(g.vx + a_dx * a_scale, -1.0f, 1.0f);
            g.vy = std::clamp(g.vy + a_dy * a_scale, -1.0f, 1.0f);
            const float len = std::sqrt(g.vx * g.vx + g.vy * g.vy);
            if (len > 1.0f) { g.vx /= len; g.vy /= len; }
            UpdateHover();
        }

        void ChangePage(int a_delta)
        {
            std::size_t n;
            {
                std::scoped_lock l(g.lock);
                n = g.entries.size();
            }
            const int pages = PageCount(n, Settings::Get().slots);
            g.page = ((g.page + a_delta) % pages + pages) % pages;
            UpdateHover();
        }

        std::atomic<Capture>                  g_capture{ Capture::kNone };
        std::chrono::steady_clock::time_point g_captureUntil{};
        std::mutex                            g_captureMsgLock;
        std::string                           g_captureMsg;

        void SetCaptureMsg(std::string a_msg, bool a_hud)
        {
            if (a_hud) {
                RE::SendHUDMessage::ShowHUDMessage(a_msg.c_str(), nullptr, true);
            }
            std::scoped_lock l(g_captureMsgLock);
            g_captureMsg = std::move(a_msg);
        }

        // Returns true if the event was used by an armed capture.
        bool HandleCapture(RE::ButtonEvent* a_btn)
        {
            const auto what = g_capture.load();
            if (what == Capture::kNone) {
                return false;
            }
            if (std::chrono::steady_clock::now() > g_captureUntil) {
                g_capture = Capture::kNone;
                SetCaptureMsg("Key capture timed out. Not changed.", false);
                return false;
            }
            if (!a_btn->IsDown()) {
                return false;
            }
            auto&      s = Settings::Get();
            const auto dev = a_btn->GetDevice();
            const auto code = a_btn->GetIDCode();
            if (dev == RE::INPUT_DEVICE::kKeyboard && code == 0x01) {
                g_capture = Capture::kNone;
                SetCaptureMsg("Key capture cancelled.", true);
                return true;
            }
            if (what == Capture::kKeyboard && dev == RE::INPUT_DEVICE::kKeyboard) {
                g_capture = Capture::kNone;
                if (code == s.openKey || code >= 0x100) {
                    SetCaptureMsg("That key opens the wheel. Options key not changed.", true);
                } else {
                    s.optionsKey = code;
                    s.Save();
                    SetCaptureMsg(std::format("Open options menu bound to key code {} (scancode 0x{:02X}).", code, code), true);
                    logger::info("options key bound to 0x{:02X}", code);
                }
                return true;
            }
            if (what == Capture::kGamepad && dev == RE::INPUT_DEVICE::kGamepad) {
                g_capture = Capture::kNone;
                if (code == s.gamepadKey) {
                    SetCaptureMsg("That button opens the wheel. Options button not changed.", true);
                } else {
                    s.optionsGamepadKey = code;
                    s.Save();
                    SetCaptureMsg(std::format("Open options menu bound to gamepad button 0x{:04X}.", code), true);
                    logger::info("options gamepad button bound to 0x{:04X}", code);
                }
                return true;
            }
            return false;
        }

        bool __stdcall OnInput(RE::InputEvent* a_event)
        {
            const auto& s = Settings::Get();
            bool consume = false;
            for (auto* ev = a_event; ev; ev = ev->next) {
                if (auto* btn = ev->AsButtonEvent()) {
                    const auto dev = btn->GetDevice();
                    const auto code = btn->GetIDCode();
                    if (HandleCapture(btn)) {
                        consume = true;
                        continue;
                    }
                    // Open options menu (unbound by default).
                    const bool optKb = s.optionsKey && dev == RE::INPUT_DEVICE::kKeyboard && code == s.optionsKey;
                    const bool optPad = s.optionsGamepadKey && dev == RE::INPUT_DEVICE::kGamepad && code == s.optionsGamepadKey;
                    if ((optKb || optPad) && !g.open) {
                        if (Caster::GameplayBlocked()) {
                            continue;
                        }
                        consume = true;
                        if (btn->IsDown()) {
                            SKSE::GetTaskInterface()->AddTask([]() { SettingsUI::Open(); });
                        }
                        continue;
                    }
                    // Keyboard: hold V and release to cast, or tap V for a sticky wheel.
                    if (dev == RE::INPUT_DEVICE::kKeyboard && code == s.openKey) {
                        if (Caster::GameplayBlocked() && !g.open) {
                            continue;
                        }
                        consume = true;
                        if (btn->IsDown()) {
                            if (g.open && g.sticky) {
                                CloseImpl(false);
                            } else if (!g.open) {
                                Open(Source::kKeyboard);
                            }
                        } else if (btn->IsUp() && g.open && !g.sticky) {
                            if (btn->HeldDuration() * 1000.0f < s.tapMs) {
                                g.sticky = true;
                            } else {
                                CloseImpl(true);
                            }
                        }
                        continue;
                    }
                    // Gamepad: hold Back to open; a short tap still opens the Wait menu.
                    if (dev == RE::INPUT_DEVICE::kGamepad && code == s.gamepadKey) {
                        if (Caster::GameplayBlocked() && !g.open) {
                            continue;
                        }
                        consume = true;
                        if (btn->IsPressed() && !g.open && btn->HeldDuration() * 1000.0f >= s.gamepadHoldMs) {
                            Open(Source::kGamepad);
                        } else if (btn->IsUp()) {
                            if (g.open) {
                                CloseImpl(true);
                            } else if (auto* q = RE::UIMessageQueue::GetSingleton()) {
                                q->AddMessage(RE::SleepWaitMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kShow, nullptr);
                            }
                        }
                        continue;
                    }
                    if (g.open && btn->IsDown()) {
                        if (dev == RE::INPUT_DEVICE::kMouse && code == 0) {  // left click
                            CloseImpl(true);
                            consume = true;
                        } else if ((dev == RE::INPUT_DEVICE::kMouse && code == 1) ||
                                   (dev == RE::INPUT_DEVICE::kKeyboard && code == 0x01)) {  // right click / Esc
                            CloseImpl(false);
                            consume = true;
                        } else if (dev == RE::INPUT_DEVICE::kMouse && (code == 8 || code == 9)) {  // wheel up / down
                            ChangePage(code == 8 ? -1 : 1);
                            consume = true;
                        } else if (dev == RE::INPUT_DEVICE::kGamepad && (code == 0x0100 || code == 0x0200)) {  // LB / RB
                            ChangePage(code == 0x0100 ? -1 : 1);
                            consume = true;
                        }
                    }
                } else if (g.open) {
                    if (auto* mm = ev->AsMouseMoveEvent(); mm && g.source == Source::kKeyboard) {
                        NudgeSelection(static_cast<float>(mm->mouseInputX), static_cast<float>(mm->mouseInputY) * (s.invertMouseY ? -1.0f : 1.0f), s.mouseSensitivity / 120.0f);
                        consume = true;  // no camera turn while picking
                    } else if (auto* ts = ev->AsThumbstickEvent(); ts && ts->IsRight()) {
                        g.vx = ts->xValue;
                        g.vy = -ts->yValue;  // stick up = screen up
                        UpdateHover();
                        consume = true;
                    }
                }
            }
            return consume;
        }

        std::uint32_t WithAlpha(std::uint32_t a_col, float a_alpha)
        {
            const auto a = static_cast<std::uint32_t>(std::clamp(a_alpha, 0.0f, 1.0f) * 255.0f);
            return (a_col & 0x00FFFFFFu) | (a << 24);
        }

        void DrawWheel();

        void __stdcall OnHud()
        {
            Hud::Draw();
            DrawWheel();
        }

        void DrawWheel()
        {
            const auto& s = Settings::Get();
            const float dt = Smf::DeltaTime();
            const float step = s.openAnimMs <= 0.0f ? 1.0f : dt * 1000.0f / s.openAnimMs;
            g.anim = std::clamp(g.anim + (g.open ? step : -step), 0.0f, 1.0f);
            if (g.anim <= 0.0f) {
                return;
            }
            auto* dl = Smf::Foreground();
            if (!dl) {
                return;
            }
            const float t = 1.0f - std::pow(1.0f - g.anim, 3.0f);  // ease-out cubic
            const auto  disp = Smf::DisplaySize();
            const float ui = disp.y / 1440.0f;
            const Smf::Vec2 c{ disp.x * 0.5f, disp.y * 0.5f };
            const float rOut = s.radius * ui * (0.85f + 0.15f * t);
            const float rIn = std::max(rOut - s.thickness * ui, 10.0f);

            std::vector<Entry> view;
            int page = g.page;
            int pages = 1;
            {
                std::scoped_lock l(g.lock);
                pages = PageCount(g.entries.size(), s.slots);
                page = std::min(page, pages - 1);
                const std::size_t start = static_cast<std::size_t>(page * s.slots);
                for (std::size_t i = start; i < g.entries.size() && i < start + s.slots; ++i) {
                    view.push_back(g.entries[i]);
                }
            }
            const int n = static_cast<int>(view.size());
            const int hov = g.hovered;

            Smf::CircleFilled(dl, c, rOut + 6.0f * ui, WithAlpha(0xFF101010, 0.55f * t));
            if (n == 0) {
                const char* msg = "No powers or shouts found";
                const auto  sz = Smf::TextSize(msg);
                Smf::Text(dl, { c.x - sz.x * 0.5f, c.y - sz.y * 0.5f }, WithAlpha(0xFFFFFFFF, t), msg);
                return;
            }
            const float seg = 2 * kPi / n;
            const float gap = n > 1 ? 0.012f : 0.0f;
            for (int i = 0; i < n; ++i) {
                const float a0 = -kPi / 2 + i * seg + gap;
                const float a1 = -kPi / 2 + (i + 1) * seg - gap;
                const int   steps = std::max(4, static_cast<int>(48.0f * (a1 - a0) / (2 * kPi)) + 2);
                const bool  isHover = i == hov;
                const float grow = isHover ? 8.0f * ui : 0.0f;
                std::vector<Smf::Vec2> pts;
                pts.reserve(steps * 2 + 2);
                for (int k = 0; k <= steps; ++k) {
                    const float a = a0 + (a1 - a0) * k / steps;
                    pts.push_back({ c.x + (rOut + grow) * std::cos(a), c.y + (rOut + grow) * std::sin(a) });
                }
                for (int k = steps; k >= 0; --k) {
                    const float a = a0 + (a1 - a0) * k / steps;
                    pts.push_back({ c.x + rIn * std::cos(a), c.y + rIn * std::sin(a) });
                }
                const std::uint32_t base = s.colorByMod ? view[i].color : 0xFFB0B0B0;
                Smf::PolyFilled(dl, pts.data(), static_cast<int>(pts.size()), WithAlpha(base, (isHover ? 0.95f : 0.55f) * t));
                Smf::Polyline(dl, pts.data(), static_cast<int>(pts.size()), WithAlpha(isHover ? 0xFFFFFFFF : 0xFF000000, 0.8f * t), true, isHover ? 2.5f : 1.0f);

                if (n <= 14) {
                    const float mid = (a0 + a1) * 0.5f;
                    const float rm = (rOut + rIn) * 0.5f;
                    std::string label = view[i].name.size() > 16 ? view[i].name.substr(0, 15) + "." : view[i].name;
                    const auto sz = Smf::TextSize(label.c_str());
                    Smf::Text(dl, { c.x + rm * std::cos(mid) - sz.x * 0.5f, c.y + rm * std::sin(mid) - sz.y * 0.5f }, WithAlpha(0xFFFFFFFF, t), label.c_str());
                }
            }
            // Centre panel: hovered entry, its type and source plugin, page indicator.
            Smf::CircleFilled(dl, c, rIn - 6.0f * ui, WithAlpha(0xFF181818, 0.85f * t));
            if (hov >= 0 && hov < n) {
                const auto& e = view[hov];
                const std::string line2 = std::format("{} - {}", e.label, e.plugin);
                const auto s1 = Smf::TextSize(e.name.c_str());
                const auto s2 = Smf::TextSize(line2.c_str());
                Smf::Text(dl, { c.x - s1.x * 0.5f, c.y - s1.y - 2.0f }, WithAlpha(0xFFFFFFFF, t), e.name.c_str());
                Smf::Text(dl, { c.x - s2.x * 0.5f, c.y + 2.0f }, WithAlpha(e.color, t), line2.c_str());
            }
            if (pages > 1) {
                const std::string p = std::format("{} / {}", page + 1, pages);
                const auto sz = Smf::TextSize(p.c_str());
                Smf::Text(dl, { c.x - sz.x * 0.5f, c.y + rIn * 0.55f }, WithAlpha(0xFFC0C0C0, t), p.c_str());
            }
        }
    }

    void Close() { ::AW::Wheel::CloseImpl(false); }

    void ArmCapture(Capture a_what)
    {
        g_captureUntil = std::chrono::steady_clock::now() + std::chrono::seconds(15);
        g_capture = a_what;
        SetCaptureMsg(a_what == Capture::kKeyboard ? "Close this menu, then press the key you want within 15 s (Esc cancels)." :
                                                     "Close this menu, then press the gamepad button you want within 15 s.",
            false);
    }

    Capture Capturing()
    {
        if (g_capture != Capture::kNone && std::chrono::steady_clock::now() > g_captureUntil) {
            g_capture = Capture::kNone;
            SetCaptureMsg("Key capture timed out. Not changed.", false);
        }
        return g_capture;
    }

    std::string LastCaptureMessage()
    {
        std::scoped_lock l(g_captureMsgLock);
        return g_captureMsg;
    }

    void Install()
    {
        if (!Smf::Available()) {
            logger::error("SKSE Menu Framework not found: the wheel cannot be drawn");
            return;
        }
        const bool hud = Smf::RegisterHud(OnHud);
        const bool input = Smf::RegisterInput(OnInput);
        logger::info("wheel installed (hud={}, input={})", hud, input);
    }
}
