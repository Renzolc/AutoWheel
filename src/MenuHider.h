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

namespace AW::MenuHider
{
    // Display-only hiding of wheel entries in the Favorites and Magic menus (SkyUI layouts).
    // A list data processor is added to the menu's SkyUI item list; it sets filterFlag = 0 on
    // entries that are on the wheel, which SkyUI's own category filter then leaves out. Nothing
    // is unfavorited or removed: the engine rebuilds the entries every time the menu opens, so
    // turning the option off (or taking an entry off the wheel) restores it on the next open.
    void Install();
}
