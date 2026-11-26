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

#include "Hud.h"
#include "Settings.h"
#include "SmfBridge.h"

namespace AW::Hud
{
    namespace
    {
        std::atomic<float> g_cooldownTotal{ 0.0f };
        std::atomic<bool>  g_poked{ true };
        float              g_idle{ 0.0f };   // render thread only
        float              g_alpha{ 0.0f };
        RE::TESForm*       g_lastItem{ nullptr };

        std::uint32_t Col(std::uint32_t a_rgb, float a_a)
        {
            return (a_rgb & 0x00FFFFFFu) | (static_cast<std::uint32_t>(std::clamp(a_a, 0.0f, 1.0f) * 255.0f) << 24);
        }
    }

    void Poke() { g_poked = true; }
    void NoteShoutCooldown(float a_sec) { g_cooldownTotal = a_sec; g_poked = true; }

    void Draw()
    {
        const auto& s = Settings::Get();
        auto*       player = RE::PlayerCharacter::GetSingleton();
        auto*       ui = RE::UI::GetSingleton();
        if (!s.hudEnabled || !player || !ui || ui->GameIsPaused() || !player->Is3DLoaded()) {
            g_alpha = 0.0f;
            return;
        }
        // Read-only peeks at engine state; pointers to forms are stable for the session.
        RE::TESForm* item = player->GetActorRuntimeData().selectedPower;
        float        remaining = 0.0f;
        if (auto* proc = player->GetActorRuntimeData().currentProcess; proc && proc->high) {
            remaining = std::max(proc->high->voiceRecoveryTime, 0.0f);
        }
        float total = g_cooldownTotal;
        if (remaining > total) {  // cooldown started outside AutoWheel (vanilla shout key)
            total = remaining;
            g_cooldownTotal = total;
        }

        const float dt = Smf::DeltaTime();
        if (g_poked.exchange(false) || item != g_lastItem || remaining > 0.0f) {
            g_idle = 0.0f;
        } else {
            g_idle += dt;
        }
        g_lastItem = item;
        const bool  visible = item && (s.hudFadeSec <= 0.0f || g_idle < s.hudFadeSec);
        g_alpha = std::clamp(g_alpha + (visible ? dt * 6.0f : -dt * 2.0f), 0.0f, 1.0f);
        if (g_alpha <= 0.0f || !item) {
            return;
        }
        auto* dl = Smf::Foreground();
        if (!dl) {
            return;
        }
        const auto  disp = Smf::DisplaySize();
        const float k = disp.y / 1440.0f * s.hudScale;
        const float a = g_alpha * s.hudOpacity;
        const Smf::Vec2 c{ disp.x * s.hudX, disp.y * s.hudY };
        const float r = 34.0f * k;

        Smf::CircleFilled(dl, c, r, Col(0x181818, 0.75f * a));
        Smf::Circle(dl, c, r, Col(0xD8C9A0, 0.9f * a), 2.0f * k);
        if (s.hudShowCooldown && remaining > 0.0f && total > 0.0f) {
            // Cooldown sweep: remaining fraction drawn clockwise from 12 o'clock.
            const float frac = std::clamp(remaining / total, 0.0f, 1.0f);
            const int   steps = std::max(3, static_cast<int>(48 * frac));
            std::vector<Smf::Vec2> pts{ c };
            for (int i = 0; i <= steps; ++i) {
                const float ang = -3.14159265f / 2 + 2 * 3.14159265f * frac * i / steps;
                pts.push_back({ c.x + (r - 3 * k) * std::cos(ang), c.y + (r - 3 * k) * std::sin(ang) });
            }
            Smf::PolyFilled(dl, pts.data(), static_cast<int>(pts.size()), Col(0x000000, 0.55f * a));
            const std::string sec = std::format("{:.0f}", std::ceil(remaining));
            const auto        sz = Smf::TextSize(sec.c_str());
            Smf::Text(dl, { c.x - sz.x * 0.5f, c.y - sz.y * 0.5f }, Col(0xFFFFFF, a), sec.c_str());
        }
        const char* name = item->GetName();
        if (name && *name) {
            const auto sz = Smf::TextSize(name);
            Smf::Text(dl, { c.x - sz.x * 0.5f, c.y + r + 6.0f * k }, Col(0xFFFFFF, a), name);
        }
    }
}
