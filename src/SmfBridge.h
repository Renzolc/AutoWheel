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

// Minimal, independently written bridge to SKSE Menu Framework's exported C ABI
// (HUD element + input callbacks) and the cimgui draw-list exports it ships.
// Only symbol names and C signatures are used; no SMF source is included.
namespace AW::Smf
{
    struct Vec2
    {
        float x, y;
    };
    struct DrawList;  // opaque ImDrawList

    using HudCallback = void(__stdcall*)();
    using InputCallback = bool(__stdcall*)(RE::InputEvent*);  // return true = consume

    bool Available();
    bool RegisterHud(HudCallback a_cb);
    bool RegisterInput(InputCallback a_cb);

    // Per-frame draw helpers (render thread, inside the HUD callback only).
    DrawList* Foreground();
    Vec2      DisplaySize();
    float     DeltaTime();
    Vec2      TextSize(const char* a_text);
    void      PolyFilled(DrawList* a_dl, const Vec2* a_pts, int a_count, std::uint32_t a_col);
    void      Polyline(DrawList* a_dl, const Vec2* a_pts, int a_count, std::uint32_t a_col, bool a_closed, float a_thickness);
    void      CircleFilled(DrawList* a_dl, Vec2 a_c, float a_r, std::uint32_t a_col);
    void      Circle(DrawList* a_dl, Vec2 a_c, float a_r, std::uint32_t a_col, float a_thickness);
    void      Text(DrawList* a_dl, Vec2 a_pos, std::uint32_t a_col, const char* a_text);
}
