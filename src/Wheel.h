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

namespace AW::Wheel
{
    void Install();  // registers SMF HUD + input callbacks
    void Close();    // closes without casting (settings page opening, etc.)

    // Options-menu key capture (used by the SMF page): the next key / gamepad button pressed
    // in gameplay within 15 s becomes the "Open options menu" bind. Esc cancels.
    enum class Capture { kNone, kKeyboard, kGamepad };
    void        ArmCapture(Capture a_what);
    Capture     Capturing();
    std::string LastCaptureMessage();
}
